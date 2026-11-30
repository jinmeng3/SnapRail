#pragma once

#include <cstddef>
#include <cstdint>

struct SnapRailDepthwiseRow {
    const float *src;
    float *dst;
    const float *weights;
    std::size_t row_stride;
    int length;
    int stride;
    float bias;
    int rows;
};
static_assert(offsetof(SnapRailDepthwiseRow, row_stride) == 24 &&
              offsetof(SnapRailDepthwiseRow, length) == 32 &&
              offsetof(SnapRailDepthwiseRow, stride) == 36 &&
              offsetof(SnapRailDepthwiseRow, bias) == 40 &&
              offsetof(SnapRailDepthwiseRow, rows) == 44, "depthwise assembly ABI");

extern "C" {
void SnapRail_fp16_to_fp32_f16c(const std::uint16_t *src, float *dst, std::size_t count);
void SnapRail_conv2d_mk_block8(const float *weights, const float *positions, int k, float *acc);
void SnapRail_conv2d_mk_block8_pair(const float *weights, const float *positions, int k, float *acc);
void SnapRail_deconv2_sse2(const float *input, const float *weights, float *output, int width,
                           std::size_t plane, std::size_t weight_stride, int channels);
void SnapRail_deconv2_fma(const float *input, const float *weights, float *output, int width,
                          std::size_t plane, std::size_t weight_stride, int channels);
void SnapRail_matvec_sse2(const float *input, const float *weights, float *output, int n,
                         std::size_t row_stride, int rows);
void SnapRail_matvec_fma(const float *input, const float *weights, float *output, int n,
                        std::size_t row_stride, int rows);
void SnapRail_matvec_wide_fma(const float *input, const float *weights, float *output, int n,
                             std::size_t row_stride, int rows);
void SnapRail_weighted_v_sse2(const float *scores, const float *v, float *output, int tokens,
                             std::size_t row_stride, int dimensions);
void SnapRail_weighted_v_fma(const float *scores, const float *v, float *output, int tokens,
                            std::size_t row_stride, int dimensions);
void SnapRail_depthwise3_sse2(const SnapRailDepthwiseRow *row);
void SnapRail_depthwise5_sse2(const SnapRailDepthwiseRow *row);
void SnapRail_depthwise3_fma(const SnapRailDepthwiseRow *row);
void SnapRail_depthwise5_fma(const SnapRailDepthwiseRow *row);
}
