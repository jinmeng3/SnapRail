#include "ocr_crop.h"
#include "text_angle.h"

#if defined(SNAPRAIL_INFERENCE_ASM)
#include "ocr_crop_kernels.h"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <new>

namespace ocr_crop {

namespace {

// An inverse projective map from a unit output rectangle to the input quad.
// Bilinear interpolation of corner *positions* cannot undo camera perspective:
// it bends lines which do not run parallel to the interpolated edges.
std::vector<uint8_t> extract_projective(const uint8_t * pixels, int width, int height, int channels, const float qx[4],
                                        const float qy[4], int padding, int * out_width, int * out_height,
                                        bool ordered = false) {
    if (channels != 1 && channels != 3 && channels != 4) return {};
    if (width > 32768 || height > 32768 || padding > 8192) return {};
    std::array<int, 4> order{ 0, 1, 2, 3 };
    double cx = 0, cy = 0;
    for (int i = 0; i < 4; ++i) {
        if (!std::isfinite(qx[i]) || !std::isfinite(qy[i]) || std::abs(qx[i]) > 4.0 * width ||
            std::abs(qy[i]) > 4.0 * height)
            return {};
        cx += qx[i] * 0.25;
        cy += qy[i] * 0.25;
    }
    // Sorting around the centroid keeps all four corners distinct, including
    // 45-degree diamonds where sum/difference extrema can choose one twice.
    if (!ordered) {
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            return std::atan2(qy[a] - cy, qx[a] - cx) < std::atan2(qy[b] - cy, qx[b] - cx);
        });
        auto first = std::min_element(order.begin(), order.end(), [&](int a, int b) {
            const double sa = double(qx[a]) + qy[a], sb = double(qx[b]) + qy[b];
            return sa == sb ? qy[a] < qy[b] : sa < sb;
        });
        std::rotate(order.begin(), first, order.end());
    }
    std::array<double, 4> x{}, y{};
    for (int i = 0; i < 4; ++i) {
        x[i] = qx[order[i]];
        y[i] = qy[order[i]];
    }
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4, k = (i + 2) % 4;
        const double cross = (x[j] - x[i]) * (y[k] - y[j]) - (y[j] - y[i]) * (x[k] - x[j]);
        if (cross <= 1e-6) return {}; // repeated, concave, or collinear corners
    }
    const double dx1 = x[1] - x[2], dx2 = x[3] - x[2];
    const double dy1 = y[1] - y[2], dy2 = y[3] - y[2];
    const double sx = x[0] - x[1] + x[2] - x[3], sy = y[0] - y[1] + y[2] - y[3];
    const double det = dx1 * dy2 - dx2 * dy1;
    if (std::abs(det) < 1e-9) return {};
    const double g = (sx * dy2 - dx2 * sy) / det;
    const double h = (dx1 * sy - sx * dy1) / det;
    if (std::min({ 1.0, 1.0 + g, 1.0 + h, 1.0 + g + h }) <= 1e-9) return {};
    const double a = x[1] - x[0] + g * x[1], b = x[3] - x[0] + h * x[3];
    const double d = y[1] - y[0] + g * y[1], e = y[3] - y[0] + h * y[3];
    auto dist = [&](int i, int j) { return std::hypot(x[i] - x[j], y[i] - y[j]); };
    const int pad = std::max(0, padding);
    // Ordered photo coordinates name pixel centres, so an identity rectangle
    // [0,w-1] must retain w pixels. Keep historical OCR-region sizes unchanged.
    const double wd = std::round(std::max(dist(0, 1), dist(3, 2))) + 2.0 * pad + (ordered ? 1.0 : 0.0);
    const double hd = std::round(std::max(dist(0, 3), dist(1, 2))) + 2.0 * pad + (ordered ? 1.0 : 0.0);
    if (wd < 1 || hd < 1 || wd > 32768 || hd > 32768 || wd * hd > 64.0 * 1024 * 1024) return {};
    const int ow = int(wd), oh = int(hd);
    std::vector<uint8_t> result;
    try {
        result.resize(size_t(ow) * oh * channels);
    } catch (const std::bad_alloc &) {
        return {};
    }
    for (int oy = 0; oy < oh; ++oy) {
        const double v = std::clamp(double(oy - pad) / std::max(1, oh - 1 - 2 * pad), 0.0, 1.0);
        for (int ox = 0; ox < ow; ++ox) {
            const double u = std::clamp(double(ox - pad) / std::max(1, ow - 1 - 2 * pad), 0.0, 1.0);
            const double den = 1.0 + g * u + h * v;
            const double px = std::clamp((a * u + b * v + x[0]) / den, 0.0, double(width - 1));
            const double py = std::clamp((d * u + e * v + y[0]) / den, 0.0, double(height - 1));
            const int ix = int(px), iy = int(py), jx = std::min(ix + 1, width - 1), jy = std::min(iy + 1, height - 1);
            const double fx = px - ix, fy = py - iy;
            for (int c = 0; c < channels; ++c) {
                const double top = pixels[(size_t(iy) * width + ix) * channels + c] * (1.0 - fx) +
                                   pixels[(size_t(iy) * width + jx) * channels + c] * fx;
                const double bottom = pixels[(size_t(jy) * width + ix) * channels + c] * (1.0 - fx) +
                                      pixels[(size_t(jy) * width + jx) * channels + c] * fx;
                result[(size_t(oy) * ow + ox) * channels + c] = uint8_t(std::lround(top * (1.0 - fy) + bottom * fy));
            }
        }
    }
    if (out_width) *out_width = ow;
    if (out_height) *out_height = oh;
    return result;
}
double cubic_weight(double x) {
    constexpr double a = -0.75;
    x = std::abs(x);
    if (x <= 1.0) return ((a + 2.0) * x - (a + 3.0)) * x * x + 1.0;
    if (x < 2.0) return ((a * x - 5.0 * a) * x + 8.0 * a) * x - 4.0 * a;
    return 0.0;
}

std::vector<uint8_t> extract_paddle_quad(const uint8_t *pixels, int width, int height, int channels,
                                         const float qx[4], const float qy[4], int *out_width, int *out_height) {
    if (out_width) *out_width = 0;
    if (out_height) *out_height = 0;
    if (!pixels || !qx || !qy || width < 2 || height < 2 ||
        (channels != 1 && channels != 3 && channels != 4) || width > 32768 || height > 32768)
        return {};

    std::array<int, 4> order{0, 1, 2, 3};
    double cx = 0.0, cy = 0.0;
    for (int i = 0; i < 4; ++i) {
        if (!std::isfinite(qx[i]) || !std::isfinite(qy[i]) || std::abs(qx[i]) > 4.0 * width ||
            std::abs(qy[i]) > 4.0 * height)
            return {};
        cx += qx[i] * 0.25;
        cy += qy[i] * 0.25;
    }
    std::sort(order.begin(), order.end(), [&](int lhs, int rhs) {
        return std::atan2(qy[lhs] - cy, qx[lhs] - cx) < std::atan2(qy[rhs] - cy, qx[rhs] - cx);
    });
    const auto first = std::min_element(order.begin(), order.end(), [&](int lhs, int rhs) {
        const double sl = double(qx[lhs]) + qy[lhs], sr = double(qx[rhs]) + qy[rhs];
        return sl == sr ? qy[lhs] < qy[rhs] : sl < sr;
    });
    std::rotate(order.begin(), first, order.end());

    std::array<double, 4> x{}, y{};
    for (int i = 0; i < 4; ++i) {
        x[i] = qx[order[i]];
        y[i] = qy[order[i]];
    }
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4, k = (i + 2) % 4;
        const double cross = (x[j] - x[i]) * (y[k] - y[j]) - (y[j] - y[i]) * (x[k] - x[j]);
        if (cross <= 1e-6) return {};
    }

    const auto dist = [&](int lhs, int rhs) { return std::hypot(x[lhs] - x[rhs], y[lhs] - y[rhs]); };
    const int ow = static_cast<int>(std::max(dist(0, 1), dist(3, 2)));
    const int oh = static_cast<int>(std::max(dist(0, 3), dist(1, 2)));
    if (ow <= 0 || oh <= 0 || ow > 32768 || oh > 32768 || std::uint64_t(ow) * oh > 64ull * 1024 * 1024)
        return {};

    const double dx1 = x[1] - x[2], dx2 = x[3] - x[2];
    const double dy1 = y[1] - y[2], dy2 = y[3] - y[2];
    const double sx = x[0] - x[1] + x[2] - x[3], sy = y[0] - y[1] + y[2] - y[3];
    const double det = dx1 * dy2 - dx2 * dy1;
    if (std::abs(det) < 1e-9) return {};
    const double g = (sx * dy2 - dx2 * sy) / det;
    const double h = (dx1 * sy - sx * dy1) / det;
    if (std::min({1.0, 1.0 + g, 1.0 + h, 1.0 + g + h}) <= 1e-9) return {};
    const double a = x[1] - x[0] + g * x[1], b = x[3] - x[0] + h * x[3];
    const double d = y[1] - y[0] + g * y[1], e = y[3] - y[0] + h * y[3];
    std::vector<uint8_t> crop;
    try {
        crop.resize(static_cast<size_t>(ow) * oh * channels);
    } catch (const std::bad_alloc &) {
        return {};
    }
    for (int oy = 0; oy < oh; ++oy) {
        const double v = double(oy) / oh;
        for (int ox = 0; ox < ow; ++ox) {
            const double u = double(ox) / ow;
            const double den = 1.0 + g * u + h * v;
            const double px = std::clamp((a * u + b * v + x[0]) / den, 0.0, double(width - 1));
            const double py = std::clamp((d * u + e * v + y[0]) / den, 0.0, double(height - 1));
            const int ix = static_cast<int>(std::floor(px)), iy = static_cast<int>(std::floor(py));
            const size_t offset = (static_cast<size_t>(oy) * ow + ox) * channels;
            for (int c = 0; c < channels; ++c) {
                double value = 0.0;
                for (int ky = -1; ky <= 2; ++ky) {
                    const int syi = std::clamp(iy + ky, 0, height - 1);
                    const double wy = cubic_weight(py - (iy + ky));
                    for (int kx = -1; kx <= 2; ++kx) {
                        const int sxi = std::clamp(ix + kx, 0, width - 1);
                        const double wx = cubic_weight(px - (ix + kx));
                        value += pixels[(static_cast<size_t>(syi) * width + sxi) * channels + c] * wx * wy;
                    }
                }
                crop[offset + c] = static_cast<uint8_t>(std::clamp(std::nearbyint(value), 0.0, 255.0));
            }
        }
    }

    if (double(oh) / ow >= 1.5) {
        std::vector<uint8_t> rotated;
        try {
            rotated.resize(crop.size());
        } catch (const std::bad_alloc &) {
            return {};
        }
        for (int oy = 0; oy < oh; ++oy)
            for (int ox = 0; ox < ow; ++ox) {
                const size_t src = (static_cast<size_t>(oy) * ow + ox) * channels;
                const size_t dst = (static_cast<size_t>(ow - 1 - ox) * oh + oy) * channels;
                std::memcpy(rotated.data() + dst, crop.data() + src, static_cast<size_t>(channels));
            }
        crop.swap(rotated);
        if (out_width) *out_width = oh;
        if (out_height) *out_height = ow;
    } else {
        if (out_width) *out_width = ow;
        if (out_height) *out_height = oh;
    }
    return crop;
}

} // namespace

std::vector<uint8_t> extract_quad_projective_ordered(const uint8_t * pixels, int width, int height, int channels,
                                                     const float qx[4], const float qy[4], int * out_width,
                                                     int * out_height) {
    if (out_width) *out_width = 0;
    if (out_height) *out_height = 0;
    if (!pixels || !qx || !qy || width < 2 || height < 2) return {};
    // The editor's labelled corners carry orientation; never reorder them.
    for (int i = 0; i < 4; ++i)
        if (!std::isfinite(qx[i]) || !std::isfinite(qy[i]) || qx[i] < 0 || qy[i] < 0 || qx[i] > width - 1 ||
            qy[i] > height - 1)
            return {};
    return extract_projective(pixels, width, height, channels, qx, qy, 0, out_width, out_height, true);
}

orientation_info orient_180_rgb_info(std::vector<uint8_t> & pixels, int width, int height) {
    orientation_info info;
    if (width < 8 || height < 8 || pixels.size() != (size_t)width * height * 3) return info;
    std::vector<uint8_t> gray((size_t)width * height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            const uint8_t * p = pixels.data() + ((size_t)y * width + x) * 3;
            gray[(size_t)y * width + x] = (uint8_t)((77 * p[0] + 150 * p[1] + 29 * p[2] + 128) >> 8);
        }
    }
    float confidence = 0.0f;
    info.angle = detect_text_angle(gray.data(), width, height, &confidence);
    info.confidence = confidence;
    if (info.angle != 180 || confidence < 0.75f) return info;
    for (int y = 0; y < (height + 1) / 2; y++) {
        for (int x = 0; x < width; x++) {
            const size_t a = ((size_t)y * width + x) * 3;
            const size_t b = ((size_t)(height - 1 - y) * width + (width - 1 - x)) * 3;
            if (a >= b) continue;
            for (int c = 0; c < 3; c++) std::swap(pixels[a + c], pixels[b + c]);
        }
    }
    info.corrected = true;
    return info;
}

orientation_info orient_180_gray_info(std::vector<uint8_t> & pixels, int width, int height) {
    orientation_info info;
    if (width < 8 || height < 8 || pixels.size() != (size_t)width * height) return info;
    float confidence = 0.0f;
    info.angle = detect_text_angle(pixels.data(), width, height, &confidence);
    info.confidence = confidence;
    if (info.angle != 180 || confidence < 0.75f) return info;
    for (int y = 0; y < (height + 1) / 2; y++) {
        for (int x = 0; x < width; x++) {
            const size_t a = (size_t)y * width + x;
            const size_t b = (size_t)(height - 1 - y) * width + (width - 1 - x);
            if (a < b) std::swap(pixels[a], pixels[b]);
        }
    }
    info.corrected = true;
    return info;
}

bool orient_180_rgb(std::vector<uint8_t> & pixels, int width, int height) {
    return orient_180_rgb_info(pixels, width, height).corrected;
}

bool orient_180_gray(std::vector<uint8_t> & pixels, int width, int height) {
    return orient_180_gray_info(pixels, width, height).corrected;
}

void rotate_180_rgb(std::vector<uint8_t> & pixels, int width, int height) {
    if (width <= 0 || height <= 0 || pixels.size() != (size_t)width * height * 3) return;
    for (int y = 0; y < (height + 1) / 2; ++y)
        for (int x = 0; x < width; ++x) {
            const size_t a = ((size_t)y * width + x) * 3;
            const size_t b = ((size_t)(height - 1 - y) * width + (width - 1 - x)) * 3;
            if (a >= b) continue;
            for (int c = 0; c < 3; ++c) std::swap(pixels[a + c], pixels[b + c]);
        }
}

std::vector<uint8_t> extract(const uint8_t * pixels, int width, int height, int channels, int x, int y, int crop_w,
                             int crop_h, int padding, int * out_width, int * out_height) {
    if (out_width) *out_width = 0;
    if (out_height) *out_height = 0;
    if (!pixels || width <= 0 || height <= 0 || channels <= 0 || crop_w <= 0 || crop_h <= 0) return {};

    const int x0 = std::max(0, x - std::max(0, padding));
    const int y0 = std::max(0, y - std::max(0, padding));
    const int x1 = std::min(width, x + crop_w + std::max(0, padding));
    const int y1 = std::min(height, y + crop_h + std::max(0, padding));
    const int w = x1 - x0;
    const int h = y1 - y0;
    if (w <= 0 || h <= 0) return {};

    std::vector<uint8_t> result((size_t)w * h * channels);
    for (int row = 0; row < h; row++) {
        const uint8_t * source = pixels + ((size_t)(y0 + row) * width + x0) * channels;
        std::memcpy(result.data() + (size_t)row * w * channels, source, (size_t)w * channels);
    }
    if (out_width) *out_width = w;
    if (out_height) *out_height = h;
    return result;
}

std::vector<uint8_t> extract_quad(const uint8_t *pixels, int width, int height, int channels, const float qx[4],
                                  const float qy[4], int padding, int *out_width, int *out_height) {
    (void)padding;
    return extract_paddle_quad(pixels, width, height, channels, qx, qy, out_width, out_height);
}

std::vector<uint8_t> prepare(const uint8_t * pixels, int width, int height, int channels,
                             const prepare_options & options, int * out_width, int * out_height, int * out_channels) {
    if (out_width) *out_width = 0;
    if (out_height) *out_height = 0;
    if (out_channels) *out_channels = 0;
    if (!pixels || width <= 0 || height <= 0 || (channels != 1 && channels != 3)) return {};

    const int output_channels = options.grayscale ? 1 : channels;
    int resized_w = options.target_width > 0 ? options.target_width : width;
    int resized_h = options.target_height > 0 ? options.target_height : height;
    if (options.mode == resize_mode::preserve_aspect) {
        const double sx = options.target_width > 0 ? (double)options.target_width / width : 1.0;
        const double sy = options.target_height > 0 ? (double)options.target_height / height : 1.0;
        double scale = options.target_width > 0 && options.target_height > 0 ? std::min(sx, sy) : std::max(sx, sy);
        if (options.max_width > 0) scale = std::min(scale, (double)options.max_width / width);
        if (options.target_width == 0 && options.target_height == 0 && options.max_width > 0)
            scale = std::min(1.0, scale);
        resized_w = std::max(1, (int)std::lround(width * scale));
        resized_h = std::max(1, (int)std::lround(height * scale));
    } else if (options.max_width > 0) {
        resized_w = std::min(resized_w, options.max_width);
    }

    const int canvas_w = options.pad_to_target && options.target_width > 0 ? options.target_width : resized_w;
    const int canvas_h = options.pad_to_target && options.target_height > 0 ? options.target_height : resized_h;
    if (canvas_w <= 0 || canvas_h <= 0 || resized_w > canvas_w || resized_h > canvas_h) return {};
    std::vector<uint8_t> result((size_t)canvas_w * canvas_h * output_channels, options.pad_value);
    const int offset_x = (canvas_w - resized_w) / 2;
    const int offset_y = (canvas_h - resized_h) / 2;
    auto source_value = [&](int x, int y, int c) -> uint8_t {
        const uint8_t * p = pixels + ((size_t)y * width + x) * channels;
        if (options.grayscale) {
            if (channels == 1) return p[0];
            return (uint8_t)((77 * p[0] + 150 * p[1] + 29 * p[2] + 128) >> 8);
        }
        return p[c];
    };
    for (int y = 0; y < resized_h; y++) {
        const double source_y = ((y + 0.5) * height / resized_h) - 0.5;
        const int y0 = std::max(0, std::min(height - 1, (int)std::floor(source_y)));
        const int y1 = std::min(height - 1, y0 + 1);
        const double fy = std::max(0.0, source_y - std::floor(source_y));
        for (int x = 0; x < resized_w; x++) {
            const double source_x = ((x + 0.5) * width / resized_w) - 0.5;
            const int x0 = std::max(0, std::min(width - 1, (int)std::floor(source_x)));
            const int x1 = std::min(width - 1, x0 + 1);
            const double fx = std::max(0.0, source_x - std::floor(source_x));
            uint8_t * dst = result.data() + ((size_t)(offset_y + y) * canvas_w + offset_x + x) * output_channels;
            for (int c = 0; c < output_channels; c++) {
                const double top = source_value(x0, y0, c) * (1.0 - fx) + source_value(x1, y0, c) * fx;
                const double bottom = source_value(x0, y1, c) * (1.0 - fx) + source_value(x1, y1, c) * fx;
                dst[c] = (uint8_t)std::lround(top * (1.0 - fy) + bottom * fy);
            }
        }
    }
    if (out_width) *out_width = canvas_w;
    if (out_height) *out_height = canvas_h;
    if (out_channels) *out_channels = output_channels;
    return result;
}

} // namespace ocr_crop
