#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "ocr_engine.h"
#include "pixel_ops.h"
#include "ocr_preprocess.h"
#include "ocr_crop.h"
#include "ppocrv6_det.h"
#include "ppocrv6_ocr.h"
#include "core/env_gate.h"
#include "core/gpu_backend_pref.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {

struct File {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
    File() = default;
    File(const File &) = delete;
    File &operator=(const File &) = delete;
};

struct DetectorDeleter {
    void operator()(ppocrv6_det::context *p) const noexcept {
        try { ppocrv6_det::free(p); } catch (...) {}
    }
};
struct RecognizerDeleter {
    void operator()(ppocrv6_ocr_context *p) const noexcept {
        try { ppocrv6_ocr_free(p); } catch (...) {}
    }
};

struct Context {
    std::unique_ptr<ppocrv6_det::context, DetectorDeleter> detector;
    std::unique_ptr<ppocrv6_ocr_context, RecognizerDeleter> recognizer;
    std::vector<std::string> texts;
    std::vector<SnapRailOcrResult> results;
    std::vector<uint8_t> rgb;
    std::string detector_path, recognizer_path;
    int threads = 1;
    bool vulkan = false;
    OcrResizePlan resize_plan;
};

bool initialize(Context &ctx, bool vulkan) {
    ctx.recognizer.reset();
    ctx.detector.reset();
    ctx.results.clear();
    ctx.texts.clear();
    ctx.vulkan = vulkan;
    if (_putenv_s("CRISPEMBED_PPOCRV6_FORCE_CPU", vulkan ? "0" : "1") ||
        _putenv_s("CRISPEMBED_SHARED_GPU_BACKEND", "0") ||
        _putenv_s("CRISPEMBED_PPOCRV6_NO_GRAPH", "0") ||
        _putenv_s("CRISPEMBED_PPOCRV6_BATCH_GRAPH", "1") ||
        _putenv_s("CRISPEMBED_PPOCRV6_GRAPH_ACCEPT", "1")) return false;
    crispasr_set_gpu_backend_pref(vulkan ? "vulkan" : "cpu");
    try {
        ctx.detector.reset(ppocrv6_det::init(ctx.detector_path.c_str(), ctx.threads, vulkan));
        if (!ctx.detector) return false;
        ctx.recognizer.reset(ppocrv6_ocr_init(ctx.recognizer_path.c_str(), ctx.threads));
        if (!ctx.recognizer) return false;
        fprintf(stderr, "SnapRail OCR: %s models initialized\n", vulkan ? "Vulkan" : "CPU");
        return true;
    } catch (...) {
        return false;
    }
}

uint16_t le16(const uint8_t *p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

bool read_exact(HANDLE file, void *buffer, DWORD size) {
    auto *p = static_cast<uint8_t *>(buffer);
    while (size) {
        DWORD done = 0;
        if (!ReadFile(file, p, size, &done, nullptr) || done == 0) return false;
        p += done;
        size -= done;
    }
    return true;
}

bool load_bitmap(const char *path, std::vector<uint8_t> &rgb, int &width, int &height) {
    if (!path || !path[0]) return false;
    const int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
    if (chars <= 1) return false;
    std::wstring wide(static_cast<size_t>(chars), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide.data(), chars) != chars) return false;
    File file;
    file.handle = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file.handle == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER file_size;
    uint8_t header[54];
    if (!GetFileSizeEx(file.handle, &file_size) || file_size.QuadPart < sizeof header ||
        !read_exact(file.handle, header, sizeof header)) return false;
    // This is deliberately the application's BMP contract, not a general BMP decoder.
    if (header[0] != 'B' || header[1] != 'M' || le32(header + 10) != 54 || le32(header + 14) != 40 ||
        le16(header + 26) != 1 || le16(header + 28) != 32 || le32(header + 30) != BI_RGB) return false;
    const uint32_t w = le32(header + 18), h = le32(header + 22);
    // Bounds also protect the vendor crop geometry and signed pixel indexing.
    if (w == 0 || h == 0 || w > SNAPRAIL_OCR_MAX_DIM || h > SNAPRAIL_OCR_MAX_DIM) return false;
    const uint64_t pixels = uint64_t(w) * h;
    const uint64_t bytes = pixels * 4;
    if (pixels > SNAPRAIL_OCR_MAX_PIXELS ||
        bytes > uint64_t(MAXDWORD) - sizeof header || le32(header + 2) != bytes + sizeof header ||
        le32(header + 34) != bytes || uint64_t(file_size.QuadPart) != bytes + sizeof header) return false;
    width = static_cast<int>(w);
    height = static_cast<int>(h);
    rgb.resize(static_cast<size_t>(pixels) * 3);
    std::vector<uint8_t> row(static_cast<size_t>(w) * 4);
    for (int y = height - 1; y >= 0; --y) {
        if (!read_exact(file.handle, row.data(), static_cast<DWORD>(row.size()))) return false;
        uint8_t *dst = rgb.data() + static_cast<size_t>(y) * width * 3;
        pixel_bgra_to_rgb(dst, row.data(), static_cast<std::size_t>(width));
    }
    return true;
}

void compact_bgra_to_rgb(uint8_t *pixels, size_t count) {
    // Compact forward: each RGB write ends before the next unread BGRA pixel.
    for (size_t i = 0; i < count; ++i) {
        const uint8_t b = pixels[4 * i], g = pixels[4 * i + 1], r = pixels[4 * i + 2];
        pixels[3 * i] = r;
        pixels[3 * i + 1] = g;
        pixels[3 * i + 2] = b;
    }
}

// PaddleOCR TextDetector: pad tiny images, limit the maximum side to 960,
// truncate the scaled dimensions, then round each to the nearest multiple of 32.
std::vector<ppocrv6_det::box> detect(Context &ctx, const uint8_t *pixels, int w, int h, int channels, bool bgra) {
    int source_w = w, source_h = h;
    std::vector<uint8_t> padded;
    const uint8_t *source = pixels;
    if (h + w < 64) {
        source_w = std::max(32, w);
        source_h = std::max(32, h);
        padded.assign(static_cast<size_t>(source_w) * source_h * channels, 0);
        for (int y = 0; y < h; ++y)
            std::memcpy(padded.data() + static_cast<size_t>(y) * source_w * channels,
                        pixels + static_cast<size_t>(y) * w * channels, static_cast<size_t>(w) * channels);
        source = padded.data();
    }

    const double scale = std::min(1.0, 960.0 / std::max(source_w, source_h));
    int resize_w = static_cast<int>(source_w * scale);
    int resize_h = static_cast<int>(source_h * scale);
    if (std::max(resize_w, resize_h) > 4000) {
        const double side_scale = 4000.0 / std::max(resize_w, resize_h);
        resize_w = static_cast<int>(resize_w * side_scale);
        resize_h = static_cast<int>(resize_h * side_scale);
    }
    auto round32 = [](int value) {
        const double units = value / 32.0;
        const int lower = static_cast<int>(std::floor(units));
        const double fraction = units - lower;
        const int nearest = lower + (fraction > 0.5 || (fraction == 0.5 && (lower & 1)) ? 1 : 0);
        return std::max(32, nearest * 32);
    };
    const int rw = round32(resize_w), rh = round32(resize_h);
    std::vector<uint8_t> resized;
    const uint8_t *input = source;
    int input_channels = channels;
    bool input_bgra = bgra;
    if (rw != source_w || rh != source_h) {
        resized.resize(static_cast<size_t>(rw) * rh * 3);
        ocr_resize_prepare(ctx.resize_plan, source_w, rw);
        if (bgra) ocr_resize_bgra_rgb(resized.data(), source, source_w, source_h, rw, rh, ctx.resize_plan.columns.data());
        else ocr_resize_rgb(resized.data(), source, source_w, source_h, rw, rh, ctx.resize_plan.columns.data());
        input = resized.data();
        input_channels = 3;
        input_bgra = false;
    }
    const int detect_w = std::max(rw, 64), detect_h = std::max(rh, 64);
    const int pad_x = (detect_w - rw) / 2, pad_y = (detect_h - rh) / 2;
    std::vector<uint8_t> detector_padded;
    if (pad_x || pad_y) {
        detector_padded.resize(static_cast<size_t>(detect_w) * detect_h * input_channels);
        for (int y = 0; y < detect_h; ++y) {
            const int source_y = std::clamp(y - pad_y, 0, rh - 1);
            for (int x = 0; x < detect_w; ++x) {
                const int source_x = std::clamp(x - pad_x, 0, rw - 1);
                std::memcpy(detector_padded.data() + (static_cast<size_t>(y) * detect_w + x) * input_channels,
                            input + (static_cast<size_t>(source_y) * rw + source_x) * input_channels,
                            input_channels);
            }
        }
        input = detector_padded.data();
    }
    auto boxes = ppocrv6_det::detect_raw(ctx.detector.get(), input, detect_w, detect_h, input_channels, 0.2f, input_bgra);
    const float sx = float(source_w) / rw, sy = float(source_h) / rh;
    const bool clip = pad_x || pad_y || source_w != w || source_h != h;
    for (auto &b : boxes) {
        b.x = (b.x - pad_x) * sx; b.w *= sx;
        b.y = (b.y - pad_y) * sy; b.h *= sy;
        for (int i = 0; i < 4; ++i) {
            b.qx[i] = (b.qx[i] - pad_x) * sx;
            b.qy[i] = (b.qy[i] - pad_y) * sy;
            if (clip) {
                b.qx[i] = std::clamp(b.qx[i], 0.0f, float(w - 1));
                b.qy[i] = std::clamp(b.qy[i], 0.0f, float(h - 1));
            }
        }
        if (clip) {
            const float right = std::clamp(b.x + b.w, 0.0f, float(w - 1));
            const float bottom = std::clamp(b.y + b.h, 0.0f, float(h - 1));
            b.x = std::clamp(b.x, 0.0f, float(w - 1));
            b.y = std::clamp(b.y, 0.0f, float(h - 1));
            b.w = right - b.x;
            b.h = bottom - b.y;
        }
    }
    if (clip) {
        boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const auto &b) {
            return b.w <= 0.0f || b.h <= 0.0f;
        }), boxes.end());
    }
    return boxes;
}

bool detector_succeeded(const Context &ctx) {
    int h = 0, w = 0;
    const float *prob = ppocrv6_det::last_probability(ctx.detector.get(), &h, &w);
    if (!prob || h <= 0 || w <= 0 || h > 1024 || w > 1024) return false;
    const size_t count = static_cast<size_t>(h) * w;
    for (size_t i = 0; i < count; ++i)
        if (!std::isfinite(prob[i])) return false;
    return true;
}


enum class RunStatus { success, invalid_input, inference_failure };
RunStatus run(Context &ctx, const uint8_t *source_pixels, int width, int height, int source_channels, bool bgra) {
    auto boxes = detect(ctx, source_pixels, width, height, source_channels, bgra);
    if (!detector_succeeded(ctx)) return RunStatus::inference_failure;
    if (boxes.empty()) return RunStatus::success;
    if (boxes.size() > static_cast<size_t>(std::numeric_limits<int>::max())) return RunStatus::invalid_input;

    constexpr size_t crop_batch_limit = 6;
    constexpr int text_capacity = 4096;
    const size_t n = boxes.size();
    ctx.texts.resize(n);
    ctx.results.reserve(n);
    const size_t result_count = ctx.results.size();
    auto fail = [&]() {
        ctx.results.resize(result_count);
        return RunStatus::invalid_input;
    };

    for (auto &b : boxes) {
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.w) || !std::isfinite(b.h) ||
            !std::isfinite(b.score) || b.x < 0 || b.y < 0 || b.w <= 0 || b.h <= 0 ||
            b.x > width || b.y > height || b.w > width || b.h > height) return fail();
        for (int k = 0; k < 4; ++k) {
            if (!std::isfinite(b.qx[k]) || !std::isfinite(b.qy[k])) return fail();
            // DB postprocessing can unclip a valid border box slightly outside the image.
            b.qx[k] = std::clamp(b.qx[k], 0.0f, static_cast<float>(width - 1));
            b.qy[k] = std::clamp(b.qy[k], 0.0f, static_cast<float>(height - 1));
        }
    }

    // Match PaddleOCR TextSystem.sorted_boxes: top-to-bottom, left-to-right,
    // with a 10-pixel row tolerance.
    std::stable_sort(boxes.begin(), boxes.end(), [](const auto &a, const auto &b) {
        if (a.qy[0] != b.qy[0]) return a.qy[0] < b.qy[0];
        return a.qx[0] < b.qx[0];
    });
    for (size_t i = 1; i < boxes.size(); ++i) {
        for (size_t j = i; j > 0; --j) {
            if (std::abs(boxes[j].qy[0] - boxes[j - 1].qy[0]) < 10.0f &&
                boxes[j].qx[0] < boxes[j - 1].qx[0])
                std::swap(boxes[j], boxes[j - 1]);
            else
                break;
        }
    }

    std::vector<size_t> order(n);
    for (size_t i = 0; i < n; ++i) order[i] = i;
    auto aspect_ratio = [&](size_t i) {
        const auto &b = boxes[i];
        float crop_w = b.w, crop_h = b.h;
        if (std::hypot(b.qx[1] - b.qx[0], b.qy[1] - b.qy[0]) > 1.0f) {
            crop_w = std::max(std::hypot(b.qx[1] - b.qx[0], b.qy[1] - b.qy[0]),
                              std::hypot(b.qx[2] - b.qx[3], b.qy[2] - b.qy[3]));
            crop_h = std::max(std::hypot(b.qx[3] - b.qx[0], b.qy[3] - b.qy[0]),
                              std::hypot(b.qx[2] - b.qx[1], b.qy[2] - b.qy[1]));
        }
        int crop_width = std::max(1, static_cast<int>(crop_w));
        int crop_height = std::max(1, static_cast<int>(crop_h));
        if (crop_height / float(crop_width) >= 1.5f) std::swap(crop_width, crop_height);
        return crop_width / float(crop_height);
    };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return aspect_ratio(a) < aspect_ratio(b);
    });

    std::vector<std::vector<uint8_t>> crops;
    std::vector<int> widths, heights, channels, capacities, lengths;
    std::vector<const uint8_t *> pixels;
    std::vector<char *> outputs;
    std::vector<char> output_storage(crop_batch_limit * text_capacity);
    crops.reserve(crop_batch_limit);
    widths.reserve(crop_batch_limit);
    heights.reserve(crop_batch_limit);

    for (size_t start = 0; start < n; start += crop_batch_limit) {
        const size_t count = std::min(crop_batch_limit, n - start);
        crops.clear();
        widths.clear();
        heights.clear();
        for (size_t position = start; position < start + count; ++position) {
            const size_t i = order[position];
            const auto &b = boxes[i];
            int cw = 0, ch = 0;
            const bool quad = std::hypot(b.qx[1] - b.qx[0], b.qy[1] - b.qy[0]) > 1.0f;
            auto crop = quad ? ocr_crop::extract_quad(source_pixels, width, height, source_channels, b.qx, b.qy, 0, &cw, &ch)
                             : ocr_crop::extract(source_pixels, width, height, source_channels, int(b.x), int(b.y), int(b.w), int(b.h),
                                                 0, &cw, &ch);
            if (bgra && !crop.empty()) {
                const size_t crop_pixels = static_cast<size_t>(cw) * ch;
                compact_bgra_to_rgb(crop.data(), crop_pixels);
                crop.resize(crop_pixels * 3);
            }
            if (crop.empty() || cw <= 0 || ch <= 0) return fail();
            widths.push_back(cw);
            heights.push_back(ch);
            crops.push_back(std::move(crop));
        }

        pixels.resize(count);
        outputs.resize(count);
        channels.assign(count, 3);
        capacities.assign(count, text_capacity);
        lengths.assign(count, 0);
        for (size_t j = 0; j < count; ++j) {
            pixels[j] = crops[j].data();
            outputs[j] = output_storage.data() + j * text_capacity;
        }
        if (ppocrv6_ocr_recognize_raw_batch(ctx.recognizer.get(), pixels.data(), widths.data(), heights.data(),
                                            channels.data(), static_cast<int>(count), outputs.data(), capacities.data(),
                                            lengths.data()) != static_cast<int>(count))
            return RunStatus::inference_failure;

        for (size_t j = 0; j < count; ++j) {
            const size_t i = order[start + j];
            int length = lengths[j];
            if (length < 0 || length >= text_capacity) return RunStatus::inference_failure;
            if (length == text_capacity - 1) {
                // The vendor batch API truncates without reporting the full size.
                // Recover a saturated line through its unbounded single-line API.
                const char *text = ppocrv6_ocr_recognize_raw(ctx.recognizer.get(), pixels[j], widths[j], heights[j],
                                                            3, &length);
                if (!text || length < 0) return RunStatus::inference_failure;
                ctx.texts[i].assign(text, static_cast<size_t>(length));
            } else {
                ctx.texts[i].assign(outputs[j], static_cast<size_t>(length));
            }
        }
    }

    for (size_t i = 0; i < n; ++i) {
        if (ctx.texts[i].empty()) continue;
        const auto &b = boxes[i];
        const int length = static_cast<int>(ctx.texts[i].size());
        // This vendor API exposes detector confidence, as did the orchestrator.
        ctx.results.push_back({b.x, b.y, b.w, b.h, b.score, ctx.texts[i].c_str(), length, 0, 0, 0.0f});
    }
    return RunStatus::success;
}

bool valid_bgra(const uint8_t *pixels, int width, int height, size_t stride_bytes, size_t data_bytes) {
    if (!pixels || width <= 0 || height <= 0 || width > SNAPRAIL_OCR_MAX_DIM || height > SNAPRAIL_OCR_MAX_DIM)
        return false;
    const size_t row_bytes = static_cast<size_t>(width) * 4;
    const size_t rows = static_cast<size_t>(height - 1);
    const uint64_t pixel_count = uint64_t(width) * height;
    if (pixel_count > SNAPRAIL_OCR_MAX_PIXELS || stride_bytes < row_bytes ||
        rows > (std::numeric_limits<size_t>::max() - row_bytes) / stride_bytes ||
        data_bytes < rows * stride_bytes + row_bytes) return false;
    return true;
}

bool load_bgra(Context &ctx, const uint8_t *pixels, int width, int height,
               size_t stride_bytes, size_t data_bytes) {
    if (!valid_bgra(pixels, width, height, stride_bytes, data_bytes)) return false;
    const size_t pixel_count = static_cast<size_t>(width) * height;
    ctx.rgb.resize(pixel_count * 3);
    for (int y = 0; y < height; ++y)
        pixel_bgra_to_rgb(ctx.rgb.data() + static_cast<size_t>(y) * width * 3,
                          pixels + static_cast<size_t>(y) * stride_bytes, static_cast<size_t>(width));
    return true;
}

template <typename Prepare, typename Execute>
const SnapRailOcrResult *run_request(void *context, int *count, const Prepare &prepare, const Execute &execute) {
    if (!count) return nullptr;
    *count = -1;
    if (!context) return nullptr;
    auto &ctx = *static_cast<Context *>(context);
    ctx.results.clear();
    bool prepared = false;
    try { prepared = prepare(ctx); } catch (...) {}
    if (!prepared) return nullptr;

    RunStatus status = RunStatus::inference_failure;
    try { status = execute(ctx); } catch (...) {}
    if (status == RunStatus::inference_failure && ctx.vulkan) {
        fprintf(stderr, "SnapRail OCR: Vulkan inference failed; retrying on CPU\n");
        try {
            if (initialize(ctx, false)) status = execute(ctx);
        } catch (...) {}
    }
    if (status != RunStatus::success) {
        ctx.results.clear();
        return nullptr;
    }
    *count = static_cast<int>(ctx.results.size());
    return ctx.results.empty() ? nullptr : ctx.results.data();
}

} // namespace

extern "C" void *SnapRail_ocr_init(const char *det, const char *rec, int threads) {
    if (!det || !det[0] || !rec || !rec[0]) return nullptr;
    try {
        auto ctx = std::make_unique<Context>();
        ctx->detector_path = det;
        ctx->recognizer_path = rec;
        ctx->threads = std::max(1, threads);
        bool force_cpu;
#if defined(SNAPRAIL_CPU_ONLY)
        force_cpu = true;
#elif defined(SNAPRAIL_VULKAN_PREFERRED)
        force_cpu = false;
#else
        WCHAR backend[16] = {0};
        const DWORD backend_len = GetEnvironmentVariableW(L"SNAPRAIL_OCR_BACKEND", backend, 16);
        force_cpu = backend_len == 3 && _wcsicmp(backend, L"cpu") == 0;
#endif
        bool vulkan = false;
        if (!force_cpu) {
            try { vulkan = crispasr_gpu_device_kind_present("Vulkan"); }
            catch (...) { fprintf(stderr, "SnapRail OCR: Vulkan device discovery failed; using CPU\n"); }
        }
        if (!initialize(*ctx, vulkan)) {
            if (!vulkan) return nullptr;
            fprintf(stderr, "SnapRail OCR: Vulkan initialization failed; retrying on CPU\n");
            if (!initialize(*ctx, false)) return nullptr;
        }
        return ctx.release();
    } catch (...) {
        return nullptr;
    }
}

extern "C" void SnapRail_ocr_free(void *context) {
    try { delete static_cast<Context *>(context); } catch (...) {}
}

extern "C" const SnapRailOcrResult *SnapRail_ocr_run(void *context, const char *bitmap_path, int *count) {
    int width = 0, height = 0;
    return run_request(context, count,
        [bitmap_path, &width, &height](Context &ctx) { return load_bitmap(bitmap_path, ctx.rgb, width, height); },
        [&width, &height](Context &ctx) { return run(ctx, ctx.rgb.data(), width, height, 3, false); });
}

extern "C" const SnapRailOcrResult *SnapRail_ocr_run_bgra(void *context, const unsigned char *pixels,
    int width, int height, size_t stride_bytes, size_t data_bytes, int *count) {
    return run_request(context, count,
        [=](Context &ctx) {
            if (!valid_bgra(pixels, width, height, stride_bytes, data_bytes)) return false;
            if (stride_bytes == static_cast<size_t>(width) * 4) {
                std::vector<uint8_t>().swap(ctx.rgb);
                return true;
            }
            return load_bgra(ctx, pixels, width, height, stride_bytes, data_bytes);
        },
        [=](Context &ctx) {
            if (stride_bytes == static_cast<size_t>(width) * 4) return run(ctx, pixels, width, height, 4, true);
            return run(ctx, ctx.rgb.data(), width, height, 3, false);
        });
}
