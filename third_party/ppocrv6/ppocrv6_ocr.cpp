#include "ppocrv6_ocr.h"

#include "ggml.h"
#include "ggml-alloc.h"
#include "ggml-backend.h"
#include "ggml-cpu.h"
#include "core/cpu_ops.h"
#include "core/gguf_loader.h"
#include "core/gpu_backend_pref.h"
#include "crispembed_diff.h"
#include "core/env_gate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

using core_cpu::conv2d_cpu;
using core_cpu::gelu;
using core_cpu::hardswish_inplace;
using core_cpu::linear_cpu;
using core_cpu::to_f32;

struct pp_conv {
    ggml_tensor * w = nullptr;
    ggml_tensor * b = nullptr;
    int in_ch = 0, out_ch = 0, kh = 1, kw = 1, stride = 1, stride_h = 1, stride_w = 1, pad_h = 0, pad_w = 0, groups = 1;
    // Recognizer crops reuse the same convolution weights. Cache the CPU
    // representation once, matching the detector's weight policy; otherwise
    // every detected line repeats a full GGUF→F32 dequantization.
    mutable std::vector<float> wf, bf;
};

struct pp_block {
    pp_conv dw, cm1, cm2, se1, se2;
    bool se = false;
    bool residual = false;
    bool silu_act = false;
};


struct pp_graph_state {
    ggml_backend_t backend = nullptr;
    ggml_backend_sched_t sched = nullptr;
    ggml_context * graph_ctx = nullptr;
    ggml_cgraph * graph = nullptr;
    ggml_tensor * input = nullptr;
    ggml_tensor * output = nullptr;
    ggml_tensor * output_ids = nullptr;
    std::vector<int32_t> token_ids;
    bool logits_output = false;
    std::vector<std::pair<const char *, ggml_tensor *>> debug_taps;
    bool ready = false;
    // The recognizer graph has fixed crop dimensions. Keep its scheduler
    // allocation alive across line crops; rebuilding the allocation for every
    // crop defeats the persistent-graph design and needlessly re-plans backend
    // buffers.
    bool allocated = false;
    int width = 0;
    int batch = 1;
    uint32_t config = 0;
    bool reusable = false;
};

// Resident tensors and the fallback backend outlive every execution shape.
// Shape swaps move only activation ownership; model leaves are never copied.
struct pp_graph_weights {
    ggml_backend_t cpu_backend = nullptr;
    ggml_tensor * ctc_rank = nullptr;
    std::unordered_map<const ggml_tensor *, ggml_tensor *> resident;
    std::vector<ggml_context *> resident_ctxs;
    std::vector<ggml_backend_buffer_t> resident_bufs;
    uint32_t config = 0;
    bool configured = false;
};

struct ppocrv6_ocr_context {
    core_gguf::WeightLoad wl;
    ggml_backend_t backend = nullptr;
    int n_threads = 1;
    core_cpu::Conv2dRuntime conv_runtime;
    std::vector<std::string> vocab;
    std::string result;
    std::vector<float> scratch;
    int hidden = 0;
    int vocab_size = 0;
    int graph_accept_override = -1;
    int last_ch = 0;
    std::vector<pp_conv> stem;
    std::vector<std::vector<pp_block>> stages;
    pp_conv head_dw, head_pw;
    ggml_tensor * fc1_w = nullptr;
    ggml_tensor * fc1_b = nullptr;
    ggml_tensor * fc2_w = nullptr;
    ggml_tensor * fc2_b = nullptr;
    std::vector<float> fc1_wf, fc1_bf, fc2_wf, fc2_bf;
    ggml_tensor *norm1_w = nullptr, *norm1_b = nullptr, *norm1_mean = nullptr, *norm1_var = nullptr;
    ggml_tensor *norm2_w = nullptr, *norm2_b = nullptr, *norm2_mean = nullptr, *norm2_var = nullptr;
    std::unique_ptr<crispembed_diff::Ref> diff;
    pp_graph_state graph;
    pp_graph_state cached_graph;
    pp_graph_weights graph_weights;
};

static ggml_tensor * get(const core_gguf::tensor_map & m, const std::string & n) {
    return core_gguf::try_get(m, n.c_str());
}

static pp_conv conv(const core_gguf::tensor_map & m, const std::string & n, int in, int out, int k, int stride,
                    int groups = 1, int stride_w = 0) {
    pp_conv c;
    c.w = get(m, n + ".weight");
    c.b = get(m, n + ".bias");
    c.in_ch = in;
    c.out_ch = out;
    c.kh = c.kw = k;
    c.stride = stride;
    c.stride_h = stride;
    c.stride_w = stride_w ? stride_w : stride;
    c.pad_h = c.pad_w = k / 2;
    c.groups = groups;
    return c;
}

static bool apply_conv(const pp_conv & c, const std::vector<float> & in, int h, int w, std::vector<float> & out,
                       int & oh, int & ow) {
    if (!c.w) {
        fprintf(stderr, "ppocrv6: missing convolution weight (%d -> %d, k=%dx%d)\n", c.in_ch, c.out_ch, c.kh, c.kw);
        return false;
    }
    oh = (h + 2 * c.pad_h - c.kh) / c.stride_h + 1;
    ow = (w + 2 * c.pad_w - c.kw) / c.stride_w + 1;
    out.assign((size_t)c.out_ch * oh * ow, 0.0f);
    if (c.wf.empty()) c.wf = to_f32(c.w);
    if (c.b && c.bf.empty()) c.bf = to_f32(c.b);
    const auto & ww = c.wf;
    const auto & bb = c.bf;
    // Even 2x2 kernels in the large recognizer stem use asymmetric effective
    // borders (one branch is valid, the other restores the spatial size).
    // Keep this small path explicit; it also avoids backend-specific
    // even-kernel padding behavior in the generic CPU helper.
    if (c.kh == 2 && c.kw == 2) {
        const int ci = c.in_ch / c.groups, co = c.out_ch / c.groups;
        for (int g = 0; g < c.groups; ++g)
            for (int oc = 0; oc < co; ++oc)
                for (int oy = 0; oy < oh; ++oy)
                    for (int ox = 0; ox < ow; ++ox) {
                        float sum = bb.empty() ? 0.0f : bb[g * co + oc];
                        for (int ic = 0; ic < ci; ++ic)
                            for (int ky = 0; ky < 2; ++ky)
                                for (int kx = 0; kx < 2; ++kx) {
                                    const int iy = oy * c.stride_h + ky - c.pad_h;
                                    const int ix = ox * c.stride_w + kx - c.pad_w;
                                    if (iy >= 0 && iy < h && ix >= 0 && ix < w)
                                        sum += in[(g * ci + ic) * h * w + iy * w + ix] *
                                               ww[(g * co + oc) * ci * 4 + ic * 4 + ky * 2 + kx];
                                }
                        out[(g * co + oc) * oh * ow + oy * ow + ox] = sum;
                    }
        return true;
    }
    if (c.pad_h == c.pad_w && c.stride_h == c.stride_w) {
        conv2d_cpu(in.data(), out.data(), ww.data(), bb.empty() ? nullptr : bb.data(), c.in_ch, c.out_ch, h, w, c.kh,
                   c.kw, c.stride, c.pad_h, c.groups);
    } else {
        // cpu_ops uses symmetric geometry; materialize per-axis padding and stride when needed.
        const int ph = c.pad_h, pw = c.pad_w;
        std::vector<float> padded((size_t)c.in_ch * (h + 2 * ph) * (w + 2 * pw), 0.0f);
        const int pwid = w + 2 * pw;
        for (int ch = 0; ch < c.in_ch; ++ch)
            for (int yy = 0; yy < h; ++yy)
                std::memcpy(padded.data() + (size_t)ch * (h + 2 * ph) * pwid + (yy + ph) * pwid + pw,
                            in.data() + (size_t)ch * h * w + yy * w, sizeof(float) * w);
        if (c.stride_h == c.stride_w) {
            conv2d_cpu(padded.data(), out.data(), ww.data(), bb.empty() ? nullptr : bb.data(), c.in_ch, c.out_ch,
                       h + 2 * ph, w + 2 * pw, c.kh, c.kw, c.stride_h, 0, c.groups);
        } else {
            const int cin = c.in_ch / c.groups, cout = c.out_ch / c.groups, ks = cin * c.kh * c.kw;
            for (int g = 0; g < c.groups; ++g)
                for (int oc = 0; oc < cout; ++oc)
                    for (int oy = 0; oy < oh; ++oy)
                        for (int ox = 0; ox < ow; ++ox) {
                            float sum = bb.empty() ? 0.0f : bb[g * cout + oc];
                            const float * wt = ww.data() + (g * cout + oc) * ks;
                            int kk = 0;
                            for (int ic = 0; ic < cin; ++ic)
                                for (int ky = 0; ky < c.kh; ++ky)
                                    for (int kx = 0; kx < c.kw; ++kx, ++kk)
                                        sum += padded[(size_t)(g * cin + ic) * (h + 2 * ph) * (w + 2 * pw) +
                                                      (oy * c.stride_h + ky) * (w + 2 * pw) + ox * c.stride_w + kx] *
                                               wt[kk];
                            out[(size_t)(g * cout + oc) * oh * ow + oy * ow + ox] = sum;
                        }
        }
    }
    return true;
}

static void activate(std::vector<float> & x, bool hs) {
    if (hs)
        hardswish_inplace(x.data(), (int)x.size());
    else
        for (float & v : x) v = gelu(v);
}

static void silu(std::vector<float> & x) {
    for (float & v : x) v = v / (1.0f + std::exp(-v));
}

static void bn1d(std::vector<float> & x, int channels, int length, ggml_tensor * w, ggml_tensor * b, ggml_tensor * mean,
                 ggml_tensor * var) {
    if (!w || !b || !mean || !var) return;
    auto ww = to_f32(w), bb = to_f32(b), mm = to_f32(mean), vv = to_f32(var);
    for (int c = 0; c < channels; ++c) {
        const float scale = ww[c] / std::sqrt(vv[c] + 1e-5f);
        const float shift = bb[c] - mm[c] * scale;
        for (int i = 0; i < length; ++i) x[c * length + i] = x[c * length + i] * scale + shift;
    }
}

static bool run_block(pp_block & b, std::vector<float> & x, int & h, int & w, std::vector<float> * tap_dw = nullptr,
                      std::vector<float> * tap_cm1 = nullptr) {
    std::vector<float> y, z;
    int oh, ow;
    if (!apply_conv(b.dw, x, h, w, y, oh, ow)) return false;
    if (tap_dw) *tap_dw = y;
    if (b.se) {
        // The SE convolutions operate on the global average, then scale the
        // depthwise output. Both gates are kept at F16/F32 by the quantizer.
        std::vector<float> pooled(b.dw.out_ch, 0.0f);
        for (int c = 0; c < b.dw.out_ch; ++c)
            for (int i = 0; i < oh * ow; ++i) pooled[c] += y[c * oh * ow + i];
        for (float & v : pooled) v /= float(oh * ow);
        std::vector<float> gate;
        int gh, gw;
        if (!apply_conv(b.se1, pooled, 1, 1, gate, gh, gw)) return false;
        for (float & v : gate) v = std::max(v, 0.0f);
        if (!apply_conv(b.se2, gate, 1, 1, pooled, gh, gw)) return false;
        for (float & v : pooled) v = std::min(1.0f, std::max(0.0f, (v + 3.0f) / 6.0f));
        for (int c = 0; c < b.dw.out_ch; ++c)
            for (int i = 0; i < oh * ow; ++i) y[c * oh * ow + i] *= pooled[c];
    }
    if (!apply_conv(b.cm1, y, oh, ow, z, oh, ow)) return false;
    if (b.silu_act)
        silu(z);
    else
        activate(z, false);
    if (tap_cm1) *tap_cm1 = z;
    std::vector<float> out;
    int nh, nw;
    if (!apply_conv(b.cm2, z, oh, ow, out, nh, nw)) return false;
    if (b.residual && out.size() == y.size())
        for (size_t i = 0; i < out.size(); ++i) out[i] += y[i];
    x.swap(out);
    h = nh;
    w = nw;
    return true;
}

static bool map_model(ppocrv6_ocr_context * c) {
    const auto & m = c->wl.tensors;
    constexpr int widths[4] = { 48, 48, 96, 160 };
    constexpr int block_counts[4] = { 1, 1, 3, 4 };
    c->hidden = 80;
    if (c->vocab_size == 0) c->vocab_size = (int)c->vocab.size() + 1;
    c->stem.push_back(conv(m, "rec.bb.stem.conv1.conv", 3, 24, 3, 2));
    c->stem.push_back(conv(m, "rec.bb.stem.conv2.conv", 24, 48, 3, 2));
    c->stages.resize(4);
    for (int si = 0; si < 4; ++si) {
        const std::string p = "rec.bb.blk." + std::to_string(si) + ".b.";
        for (int bi = 0; bi < block_counts[si]; ++bi) {
            const std::string q = p + std::to_string(bi);
            if (!get(m, q + ".cm1.weight")) return false;
            const int in = bi == 0 && si > 0 ? widths[si - 1] : widths[si];
            const int out = widths[si];
            pp_block b;
            const bool down = bi == 0 && (si == 2 || si == 3);
            // Tiny stage3/stage4 downsample height only, with stride (2,1).
            b.dw = conv(m, q + ".dw", in, in, 3, down ? 2 : 1, in, down ? 1 : 0);
            b.cm1 = conv(m, q + ".cm1", in, in * 2, 1, 1);
            b.cm2 = conv(m, q + ".cm2", in * 2, out, 1, 1);
            b.se = get(m, q + ".se1.weight") != nullptr;
            if (b.se) {
                b.se1 = conv(m, q + ".se1", in, std::max(1, in / 4), 1, 1);
                b.se2 = conv(m, q + ".se2", std::max(1, in / 4), in, 1, 1);
            }
            b.residual = in == out && b.dw.stride == 1;
            b.silu_act = false;
            c->stages[si].push_back(b);
        }
    }
    c->head_dw = conv(m, "rec.head.conv1", widths[3], widths[3], 5, 1, widths[3]);
    c->head_dw.kh = 1;
    c->head_dw.kw = 5;
    c->head_dw.pad_h = 0;
    c->head_dw.pad_w = 0;
    c->head_pw = conv(m, "rec.head.conv2", widths[3], widths[3], 1, 1);
    c->fc1_w = get(m, "rec.head.fc1.weight");
    c->fc1_b = get(m, "rec.head.fc1.bias");
    c->fc2_w = get(m, "rec.head.fc2.weight");
    c->fc2_b = get(m, "rec.head.fc2.bias");
    c->norm1_w = get(m, "rec.head.norm1.weight");
    c->norm1_b = get(m, "rec.head.norm1.bias");
    c->norm1_mean = get(m, "rec.head.norm1.running_mean");
    c->norm1_var = get(m, "rec.head.norm1.running_var");
    c->norm2_w = get(m, "rec.head.norm2.weight");
    c->norm2_b = get(m, "rec.head.norm2.bias");
    c->norm2_mean = get(m, "rec.head.norm2.running_mean");
    c->norm2_var = get(m, "rec.head.norm2.running_var");
    return !c->stem.empty() && c->fc2_w != nullptr;
}

// The GGUF loader owns the original leaves.  A graph backend must not consume
// those leaves directly when they live on another backend, and convolution
// kernels need an explicit [KW, KH, IC/group, OC] view.  Materialize each leaf
// once on the graph backend, preserving the contiguous GGUF order.
static ggml_tensor * pp_graph_resident(ppocrv6_ocr_context * c, const ggml_tensor * src, ggml_type type, int64_t ne0,
                                       int64_t ne1, int64_t ne2, int64_t ne3) {
    if (!src || !c->graph.backend) return nullptr;
    auto it = c->graph_weights.resident.find(src);
    if (it != c->graph_weights.resident.end()) return it->second;
    ggml_init_params ip = { ggml_tensor_overhead() + 64, nullptr, true };
    ggml_context * wc = ggml_init(ip);
    if (!wc) return nullptr;
    ggml_tensor * dst = ggml_new_tensor_4d(wc, type, ne0, ne1, ne2, ne3);
    ggml_backend_buffer_t buf = ggml_backend_alloc_ctx_tensors(wc, c->graph.backend);
    if (!dst || !buf) {
        if (buf) ggml_backend_buffer_free(buf);
        ggml_free(wc);
        return nullptr;
    }
    if (type == src->type && ggml_nelements(src) == ggml_nelements(dst)) {
        // Same-type resident (the native-quant head path and any F16->F16
        // copy): the source bytes ARE the destination bytes — copy them raw,
        // staged through the host (the source may sit in a backend buffer).
        // The old code fell into the F32 branch below for quantized types,
        // uploading raw float bit patterns as q8_0 blocks: the f16 scale
        // field decoded from float mantissa bytes lands on Inf/NaN, every
        // logit goes NaN, max_element's NaN-poisoned compare returns index 0
        // = the CTC blank, and every crop decoded to the empty string
        // (CUDA-rec "boxes=38 results=0" — Metal only dodged it because it
        // was always validated on the f16 artifact).
        if (src->buffer && ggml_backend_buffer_is_host(src->buffer)) {
            ggml_backend_tensor_set(dst, src->data, 0, ggml_nbytes(dst));
        } else {
            std::vector<uint8_t> raw(ggml_nbytes(src));
            ggml_backend_tensor_get(src, raw.data(), 0, raw.size());
            ggml_backend_tensor_set(dst, raw.data(), 0, ggml_nbytes(dst));
        }
    } else if (type == GGML_TYPE_F16) {
        std::vector<float> data = to_f32(src);
        std::vector<ggml_fp16_t> half(data.size());
        ggml_fp32_to_fp16_row(data.data(), half.data(), (int64_t)half.size());
        ggml_backend_tensor_set(dst, half.data(), 0, ggml_nbytes(dst));
    } else {
        GGML_ASSERT(type == GGML_TYPE_F32 && "pp_graph_resident: cross-type copy only converts to F16/F32");
        std::vector<float> data = to_f32(src);
        ggml_backend_tensor_set(dst, data.data(), 0, ggml_nbytes(dst));
    }
    c->graph_weights.resident[src] = dst;
    c->graph_weights.resident_ctxs.push_back(wc);
    c->graph_weights.resident_bufs.push_back(buf);
    return dst;
}

// Paddle [OC, IC/G, KH, KW] and ggml [KW, KH, IC/G, OC] have the
// same contiguous byte order. Only the metadata shape changes; avoid
// materializing an identity permutation or round-tripping F16 through F32.
static ggml_tensor * pp_graph_resident_conv(ppocrv6_ocr_context * c, const pp_conv & p, ggml_type type) {
    if (!p.w || !c->graph.backend) return nullptr;
    auto it = c->graph_weights.resident.find(p.w);
    if (it != c->graph_weights.resident.end()) return it->second;
    const int icg = p.in_ch / std::max(1, p.groups);
    const size_t n = (size_t)p.kw * p.kh * icg * p.out_ch;
    if ((size_t)ggml_nelements(p.w) < n) return nullptr;
    ggml_init_params ip = { ggml_tensor_overhead() + 64, nullptr, true };
    ggml_context * wc = ggml_init(ip);
    if (!wc) return nullptr;
    ggml_tensor * dst = ggml_new_tensor_4d(wc, type, p.kw, p.kh, icg, p.out_ch);
    ggml_backend_buffer_t buf = ggml_backend_alloc_ctx_tensors(wc, c->graph.backend);
    if (!dst || !buf) {
        if (buf) ggml_backend_buffer_free(buf);
        ggml_free(wc);
        return nullptr;
    }
    if (p.w->type == type && p.w->buffer && ggml_backend_buffer_is_host(p.w->buffer)) {
        ggml_backend_tensor_set(dst, p.w->data, 0, ggml_nbytes(dst));
    } else {
        std::vector<float> data = to_f32(p.w);
        if (type == GGML_TYPE_F16) {
            std::vector<ggml_fp16_t> half(n);
            ggml_fp32_to_fp16_row(data.data(), half.data(), (int64_t)n);
            ggml_backend_tensor_set(dst, half.data(), 0, ggml_nbytes(dst));
        } else {
            ggml_backend_tensor_set(dst, data.data(), 0, ggml_nbytes(dst));
        }
    }
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        fprintf(stderr, "[ppocrv6-graph-weight] conv=%dx%dx%dx%d type=%d\n", p.kw, p.kh, icg, p.out_ch, (int)type);
    c->graph_weights.resident[p.w] = dst;
    c->graph_weights.resident_ctxs.push_back(wc);
    c->graph_weights.resident_bufs.push_back(buf);
    return dst;
}

static ggml_tensor * pp_graph_conv(ppocrv6_ocr_context * c, ggml_context * g, ggml_tensor * x, const pp_conv & p) {
    if (!p.w) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
            fprintf(stderr, "ppocrv6 graph unsupported conv weights=%d\n", p.w ? 1 : 0);
        return nullptr;
    }
    const bool dw = p.groups == p.in_ch;
    const int icg = dw ? 1 : p.in_ch / p.groups;
    // Depthwise im2col requires F16 on Metal; regular convolutions stay F32.
    // NEGATIVE RESULT (2026-08-04, do not retry blindly): making all conv
    // residents F16 on Metal measured 33% SLOWER in an interleaved A/B
    // (receipt recognize 3.3-3.4 s vs 2.5 s, 3/3 pairs, text identical) —
    // these shapes hit a slower F16 conv path, so the bandwidth theory lost
    // to the kernel choice. CRISPEMBED_PPOCRV6_GRAPH_F16=1 re-enables the
    // experiment.
    const bool cpu_graph = ggml_backend_is_cpu(c->graph.backend);
    const ggml_type graph_type =
        cpu_graph ? GGML_TYPE_F32
                  : ((dw || core_env::on("CRISPEMBED_PPOCRV6_GRAPH_F16")) ? GGML_TYPE_F16 : GGML_TYPE_F32);
    ggml_tensor * w = pp_graph_resident_conv(c, p, graph_type);
    if (!w) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
            fprintf(stderr, "ppocrv6 graph resident conv allocation failed\n");
        return nullptr;
    }
    // Keep the generic depthwise im2col path here: it supports the explicit
    // [W,H,C] graph layout on both CPU and accelerator backends. The direct
    // depthwise kernel was tested but did not improve parity and remains out
    // of the accepted path until its layout contract is independently gated.
    // ggml names the spatial arguments x/y ([W,H]); pp_conv stores them as
    // height/width to match the scalar reference.
    // GGML_OP_CONV_2D (direct convolution, no materialized im2col) has a
    // native Metal kernel in this ggml revision; the classic path lowers to
    // im2col + mul_mat, whose intermediate is what small 48-row images are
    // bandwidth-bound on. Opt-in A/B via CRISPEMBED_PPOCRV6_CONV_DIRECT=1;
    // requires F32 input and contiguous F16/F32 kernel (both true here).
    const bool conv_direct =
        core_env::on("CRISPEMBED_PPOCRV6_CONV_DIRECT") && !ggml_backend_is_cpu(c->graph.backend);
    ggml_tensor * y = dw ? ggml_conv_2d_dw(g, w, x, p.stride_w, p.stride_h, p.pad_w, p.pad_h, 1, 1)
                         : (conv_direct ? ggml_conv_2d_direct(g, w, x, p.stride_w, p.stride_h, p.pad_w, p.pad_h, 1, 1)
                                        : ggml_conv_2d(g, w, x, p.stride_w, p.stride_h, p.pad_w, p.pad_h, 1, 1));
    if (p.b) {
        ggml_tensor * b = pp_graph_resident(c, p.b, GGML_TYPE_F32, p.out_ch, 1, 1, 1);
        if (!b) return nullptr;
        y = ggml_add(g, y, ggml_reshape_3d(g, b, 1, 1, p.out_ch));
    }
    return y;
}

static ggml_tensor * pp_graph_block(ppocrv6_ocr_context * c, ggml_context * g, ggml_tensor * x, const pp_block & b) {
    ggml_tensor * y = pp_graph_conv(c, g, x, b.dw);
    if (!y) return nullptr;
    if (b.se) {
        ggml_tensor * pooled = ggml_pool_2d(g, y, GGML_OP_POOL_AVG, y->ne[0], y->ne[1], y->ne[0], y->ne[1], 0, 0);
        ggml_tensor * gate = pp_graph_conv(c, g, pooled, b.se1);
        if (!gate) return nullptr;
        gate = ggml_relu(g, gate);
        gate = pp_graph_conv(c, g, gate, b.se2);
        if (!gate) return nullptr;
        gate = ggml_hardsigmoid(g, gate);
        y = ggml_mul(g, y, gate);
    }
    ggml_tensor * z = pp_graph_conv(c, g, y, b.cm1);
    if (!z) return nullptr;
    z = b.silu_act ? ggml_silu(g, z) : ggml_gelu(g, z);
    ggml_tensor * out = pp_graph_conv(c, g, z, b.cm2);
    if (!out) return nullptr;
    if (b.residual) out = ggml_add(g, out, y);
    return out;
}

static ggml_tensor * pp_graph_bn(ppocrv6_ocr_context * c, ggml_context * g, ggml_tensor * x, ggml_tensor * w,
                                 ggml_tensor * b, ggml_tensor * mean, ggml_tensor * var, int channels) {
    if (!w || !b || !mean || !var) return x;
    ggml_tensor * rw = pp_graph_resident(c, w, GGML_TYPE_F32, channels, 1, 1, 1);
    ggml_tensor * rb = pp_graph_resident(c, b, GGML_TYPE_F32, channels, 1, 1, 1);
    ggml_tensor * rm = pp_graph_resident(c, mean, GGML_TYPE_F32, channels, 1, 1, 1);
    ggml_tensor * rv = pp_graph_resident(c, var, GGML_TYPE_F32, channels, 1, 1, 1);
    if (!rw || !rb || !rm || !rv) return nullptr;
    ggml_tensor * scale = ggml_div(g, rw, ggml_sqrt(g, ggml_scale_bias(g, rv, 1.0f, 1e-5f)));
    ggml_tensor * shift = ggml_sub(g, rb, ggml_mul(g, rm, scale));
    scale = ggml_reshape_3d(g, scale, 1, 1, channels);
    shift = ggml_reshape_3d(g, shift, 1, 1, channels);
    return ggml_add(g, ggml_mul(g, x, scale), shift);
}


static ggml_tensor * pp_graph_linear(ppocrv6_ocr_context * c, ggml_context * g, ggml_tensor * x, ggml_tensor * wt,
                                     ggml_tensor * bias) {
    if (!wt || ggml_n_dims(wt) < 2) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) fprintf(stderr, "ppocrv6 graph missing linear weights\n");
        return nullptr;
    }
    // Residents stay F32 by default: an interleaved A/B measured F16 conv
    // residents 33% SLOWER on Metal for these shapes (3.3-3.4 s vs 2.5 s
    // receipt recognize), so half-precision is not a free lunch here. The one
    // exception worth taking: a linear weight that arrives QUANTIZED (q8_0
    // artifact) is kept in its native type on accelerator backends —
    // ggml's quantized mul_mat kernels are the fast path and the 18,710-class
    // head weight is the single biggest read in the graph.
    // CRISPEMBED_PPOCRV6_GRAPH_DEQUANT=1 restores the old upcast-everything.
    const bool native_quant = !ggml_backend_is_cpu(c->graph.backend) && ggml_is_quantized(wt->type) &&
                              !core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEQUANT");
    ggml_tensor * w = pp_graph_resident(c, wt, native_quant ? wt->type : GGML_TYPE_F32, wt->ne[0], wt->ne[1], 1, 1);
    if (!w) return nullptr;
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        fprintf(stderr, "ppocrv6 graph linear wt=%lldx%lld x=%lldx%lld\n", (long long)wt->ne[0], (long long)wt->ne[1],
                (long long)x->ne[0], (long long)x->ne[1]);
    ggml_tensor * y = ggml_mul_mat(g, w, x);
    if (bias) {
        ggml_tensor * b = pp_graph_resident(c, bias, GGML_TYPE_F32, bias->ne[0], 1, 1, 1);
        if (!b) return nullptr;
        y = ggml_add(g, y, b);
    }
    return y;
}

// The graph path is used only for the shipped tiny recognizer. Its acceptance
// gate keeps it separate from the detector's diagnostic-only graph.
// CRISPEMBED_PPOCRV6_NO_GRAPH restores the scalar reference path. Each graph
// batch is capped independently of the page's total region count; zero opts out.
static int pp_graph_max_regions() {
    const char * value = std::getenv("CRISPEMBED_PPOCRV6_GRAPH_MAX_REGIONS");
    if (!value || !*value) return 8;
    char * end = nullptr;
    const long limit = std::strtol(value, &end, 10);
    if (*end || limit < 0) return 8;
    return (int)std::min(limit, (long)INT32_MAX);
}

static bool pp_graph_enabled() {
    // FORCE_CPU normally means the scalar reference. Permit the explicit
    // batch-graph probe to select the CPU backend while still exercising the
    // GGML graph; ordinary FORCE_CPU runs remain graph-free.
    const bool off =
        pp_graph_max_regions() == 0 || core_env::on("CRISPEMBED_PPOCRV6_NO_GRAPH") ||
        (core_env::on("CRISPEMBED_PPOCRV6_FORCE_CPU") && !core_env::on("CRISPEMBED_PPOCRV6_BATCH_GRAPH"));
    return !off;
}

// A plain GPU argmax can choose a later lane on ties. Select its value,
// mask every non-maximum, then prefer the smallest index with ranks C - index.
static ggml_tensor * pp_graph_ctc_ids(ppocrv6_ocr_context * c, ggml_context * g, ggml_tensor * logits) {
    const int64_t classes = logits->ne[0], tokens = logits->ne[1];
    if (classes > (1 << 24)) return nullptr; // integer ranks must be exact in F32
    if (!c->graph_weights.ctc_rank) {
        ggml_init_params ip = {ggml_tensor_overhead() + 64, nullptr, true};
        ggml_context * wc = ggml_init(ip);
        if (!wc) return nullptr;
        ggml_tensor * rank = ggml_new_tensor_1d(wc, GGML_TYPE_F32, classes);
        ggml_backend_buffer_t buf = ggml_backend_alloc_ctx_tensors(wc, c->graph.backend);
        if (!buf) { ggml_free(wc); return nullptr; }
        std::vector<float> values((size_t)classes);
        for (int64_t i = 0; i < classes; ++i) values[(size_t)i] = float(classes - i);
        ggml_backend_tensor_set(rank, values.data(), 0, values.size() * sizeof(float));
        c->graph_weights.ctc_rank = rank;
        c->graph_weights.resident_ctxs.push_back(wc);
        c->graph_weights.resident_bufs.push_back(buf);
    }
    ggml_tensor * winner = ggml_argmax(g, logits);
    ggml_tensor * maximum = ggml_get_rows(g, ggml_reshape_3d(g, logits, 1, classes, tokens),
                                         ggml_reshape_2d(g, winner, 1, tokens));
    maximum = ggml_reshape_2d(g, maximum, 1, tokens);
    ggml_tensor * equal = ggml_scale_bias(g, ggml_sgn(g, ggml_sub(g, logits, maximum)), 1.0f, 1.0f);
    return ggml_argmax(g, ggml_mul(g, equal, c->graph_weights.ctc_rank));
}

static void pp_graph_decode(const ppocrv6_ocr_context * c, const float * logits, const int32_t * ids,
                            int tokens, int classes, std::string & text) {
    text.clear();
    int last = -1;
    for (int t = 0; t < tokens; ++t) {
        int best;
        if (ids) best = ids[t];
        else {
            const float * row = logits + (size_t)t * classes;
            best = int(std::max_element(row, row + classes) - row);
        }
        if (best > 0 && best != last && best - 1 < (int)c->vocab.size()) text += c->vocab[best - 1];
        last = best;
    }
}

static void pp_graph_dispose(pp_graph_state & plan) {
    // The scheduler still references graph tensors and shared model leaves.
    if (plan.sched) ggml_backend_sched_free(plan.sched);
    if (plan.graph_ctx) ggml_free(plan.graph_ctx);
    plan = pp_graph_state{};
}

static void pp_graph_free_residents(pp_graph_weights & weights) {
    for (auto * buffer : weights.resident_bufs)
        if (buffer) ggml_backend_buffer_free(buffer);
    for (auto * ctx : weights.resident_ctxs)
        if (ctx) ggml_free(ctx);
    weights.resident.clear();
    weights.resident_bufs.clear();
    weights.resident_ctxs.clear();
    weights.ctc_rank = nullptr;
    weights.configured = false;
}

static uint32_t pp_graph_config(const ppocrv6_ocr_context * c) {
    uint32_t flags = 0;
    const char * names[] = {
        "CRISPEMBED_PPOCRV6_GRAPH_F16", "CRISPEMBED_PPOCRV6_GRAPH_DEQUANT",
        "CRISPEMBED_PPOCRV6_CONV_DIRECT", "CRISPEMBED_PPOCRV6_GRAPH_DEBUG"
    };
    for (uint32_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (core_env::on(names[i])) flags |= 1u << i;
    if (c->diff) flags |= 1u << 5;
    const char * stop = std::getenv("CRISPEMBED_PPOCRV6_GRAPH_STOP");
    const char * stops[] = { "stem", "stage1", "stage2", "stage3", "stage4", "backbone" };
    for (uint32_t i = 0; stop && i < sizeof(stops) / sizeof(stops[0]); ++i)
        if (std::strcmp(stop, stops[i]) == 0) flags |= (i + 1) << 8;
    return flags;
}

static constexpr size_t pp_graph_cache_budget = 32u * 1024u * 1024u;

static bool pp_graph_cache_enabled() {
    const char * enabled = std::getenv("CRISPEMBED_PPOCRV6_GRAPH_CACHE");
    return !enabled || std::strcmp(enabled, "0") != 0;
}

static size_t pp_graph_plan_bytes(const pp_graph_state & plan) {
    if (!plan.ready) return 0;
    // Public GGML accounting includes every backend's scheduler allocation.
    // Reserve another 2 MiB for the fixed 4096-node scheduler's private host
    // bookkeeping, which GGML does not expose through its allocation API.
    size_t bytes = 2u * 1024u * 1024u + sizeof(plan) + ggml_get_mem_size(plan.graph_ctx);
    bytes += plan.debug_taps.capacity() * sizeof(plan.debug_taps[0]);
    bytes += std::max(plan.token_ids.capacity(), plan.output_ids ? (size_t)ggml_nelements(plan.output_ids) : size_t(0)) *
             sizeof(int32_t);
    for (int i = 0; i < ggml_backend_sched_get_n_backends(plan.sched); ++i)
        bytes += ggml_backend_sched_get_buffer_size(plan.sched, ggml_backend_sched_get_backend(plan.sched, i));
    return bytes;
}

static void pp_graph_trim_cache(ppocrv6_ocr_context * c) {
    // One active plan plus at most one extra plan within the activation budget.
    // An oversized active plan runs alone, including its CPU readback buffers.
    if (!pp_graph_cache_enabled() || pp_graph_plan_bytes(c->graph) > pp_graph_cache_budget ||
        pp_graph_plan_bytes(c->cached_graph) > pp_graph_cache_budget)
        pp_graph_dispose(c->cached_graph);
}

static bool pp_graph_build_new(ppocrv6_ocr_context * c, int width, int batch) {
    c->graph.backend = c->backend;
    if (!c->graph.backend) return false;
    if (ggml_backend_is_cpu(c->graph.backend)) {
        ggml_backend_t backends[] = { c->graph.backend };
        c->graph.sched = ggml_backend_sched_new(backends, nullptr, 1, 4096, false, false);
    } else {
        if (!c->graph_weights.cpu_backend) {
            c->graph_weights.cpu_backend = ggml_backend_cpu_init();
            if (!c->graph_weights.cpu_backend) return false;
            ggml_backend_cpu_set_n_threads(c->graph_weights.cpu_backend, std::max(1, c->n_threads));
        }
        ggml_backend_t backends[] = { c->graph.backend, c->graph_weights.cpu_backend };
        c->graph.sched = ggml_backend_sched_new(backends, nullptr, 2, 4096, false, false);
    }
    if (!c->graph.sched) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
            fprintf(stderr, "ppocrv6 graph scheduler creation failed\n");
        return false;
    }
    constexpr int H = 48;
    const size_t meta_size = ggml_tensor_overhead() * 4096 + ggml_graph_overhead_custom(4096, false);
    // GGML initializes its own metadata; avoid zero-filling an external arena.
    ggml_init_params ip = { meta_size, nullptr, true };
    c->graph.graph_ctx = ggml_init(ip);
    if (!c->graph.graph_ctx) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) fprintf(stderr, "ppocrv6 graph context creation failed\n");
        return false;
    }
    c->graph.graph = ggml_new_graph_custom(c->graph.graph_ctx, 4096, false);
    c->graph.input = ggml_new_tensor_4d(c->graph.graph_ctx, GGML_TYPE_F32, width, H, 3, batch);
    ggml_set_name(c->graph.input, "ppocrv6_graph_input");
    ggml_set_input(c->graph.input);
    ggml_tensor * x = c->graph.input;
    for (size_t stem_idx = 0; stem_idx < c->stem.size(); ++stem_idx) {
        const pp_conv & p = c->stem[stem_idx];
        x = pp_graph_conv(c, c->graph.graph_ctx, x, p);
        if (!x) {
            if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) fprintf(stderr, "ppocrv6 graph stem failed\n");
            return false;
        }
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            const char * pre_name = stem_idx == 0 ? "stem1_pre" : "stem2_pre";
            c->graph.debug_taps.push_back({ pre_name, x });
            ggml_set_output(x);
        }
        // PP-OCRv6 applies GELU after the first stem convolution only; the
        // second stem feeds the first backbone block directly.
        if (stem_idx == 0) x = ggml_gelu(c->graph.graph_ctx, x);
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            const char * name = stem_idx == 0 ? "stem1" : "stem2";
            c->graph.debug_taps.push_back({ name, x });
            ggml_set_output(x);
        }
    }
    // Profiling-only truncation at finer backbone granularity (decode is
    // garbage on these arms, same contract as GRAPH_STOP=backbone below):
    // CRISPEMBED_PPOCRV6_GRAPH_STOP=stem|stage1|stage2|stage3|stage4.
    auto stage_stop = [&](const char * name, ggml_tensor * value) -> bool {
        const char * stop = std::getenv("CRISPEMBED_PPOCRV6_GRAPH_STOP");
        if (!stop || std::strcmp(stop, name) != 0) return false;
        c->graph.output = value;
        ggml_set_name(value, "ppocrv6_graph_output");
        ggml_set_output(value);
        ggml_build_forward_expand(c->graph.graph, value);
        ggml_backend_sched_reset(c->graph.sched);
        if (!ggml_backend_sched_alloc_graph(c->graph.sched, c->graph.graph)) return false;
        c->graph.allocated = c->graph.ready = true;
        c->graph.width = width;
        c->graph.batch = batch;
        c->graph.logits_output = true; // keep the batch caller's lane; output is NOT logits
        fprintf(stderr, "ppocrv6: STAGE-STOP graph at %s (%s)\n", name, ggml_backend_name(c->graph.backend));
        return true;
    };
    if (stage_stop("stem", x)) return true;
    for (size_t stage_idx = 0; stage_idx < c->stages.size(); ++stage_idx) {
        const auto & stage = c->stages[stage_idx];
        for (const pp_block & b : stage) {
            x = pp_graph_block(c, c->graph.graph_ctx, x, b);
            if (!x) {
                if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) fprintf(stderr, "ppocrv6 graph block failed\n");
                return false;
            }
        }
        {
            static const char * names[] = { "stage1", "stage2", "stage3", "stage4" };
            if (stage_idx < sizeof(names) / sizeof(names[0])) {
                if (stage_stop(names[stage_idx], x)) return true;
                if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
                    c->graph.debug_taps.push_back({ names[stage_idx], x });
                    ggml_set_output(x);
                }
            }
        }
    }
    // Diagnostic stage-stop (profiling only, decode is garbage): truncate the
    // graph after the backbone so [ppocrv6-graph-bench] attributes compute to
    // backbone vs neck/decoder/head. CRISPEMBED_PPOCRV6_GRAPH_STOP=backbone.
    if (const char * stop = std::getenv("CRISPEMBED_PPOCRV6_GRAPH_STOP"); stop && std::strcmp(stop, "backbone") == 0) {
        c->graph.output = x;
        ggml_set_name(x, "ppocrv6_graph_output");
        ggml_set_output(x);
        ggml_build_forward_expand(c->graph.graph, x);
        ggml_backend_sched_reset(c->graph.sched);
        if (!ggml_backend_sched_alloc_graph(c->graph.sched, c->graph.graph)) return false;
        c->graph.allocated = c->graph.ready = true;
        c->graph.width = width;
        c->graph.batch = batch;
        c->graph.logits_output = true; // lie so the batch caller keeps the lane; output is NOT logits
        fprintf(stderr, "ppocrv6: STAGE-STOP graph at backbone (%s)\n", ggml_backend_name(c->graph.backend));
        return true;
    }
    // Complete the tiny graph through the CTC logits; graph failures fall
    // through to the scalar tiny recognizer.
    {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            c->graph.debug_taps.push_back({ "backbone", x });
            ggml_set_output(x);
        }
        // ggml addresses image dimensions as [W,H], while the reference
        // recognizer pools [H,W] with a 3x2 kernel and 3x2 stride. Swap the
        // arguments here so graph pooling matches the CPU sequence contract.
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
            fprintf(stderr, "ppocrv6 tiny pre-pool shape: %lld x %lld x %lld x %lld\n", (long long)x->ne[0],
                    (long long)x->ne[1], (long long)x->ne[2], (long long)x->ne[3]);
        x = ggml_pool_2d(c->graph.graph_ctx, x, GGML_OP_POOL_AVG, 2, 3, 2, 3, 0, 0);
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            c->graph.debug_taps.push_back({ "pool", x });
            ggml_set_output(x);
        }
        // Construct only the weight/shape descriptor; copying head_dw would
        // also duplicate any F32 reference weights populated by a fallback.
        pp_conv graph_head_dw = conv(c->wl.tensors, "rec.head.conv1", c->head_dw.in_ch, c->head_dw.out_ch,
                                     5, 1, c->head_dw.groups);
        graph_head_dw.kh = 1;
        graph_head_dw.pad_h = 0;
        // The CPU reference materializes two zero columns on both sides and
        // then performs a valid 1x5 convolution; express that equivalently as
        // explicit graph padding.
        graph_head_dw.pad_w = 2;
        x = pp_graph_conv(c, c->graph.graph_ctx, x, graph_head_dw);
        if (!x) {
            if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) fprintf(stderr, "ppocrv6 graph head failed\n");
            return false;
        }
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            c->graph.debug_taps.push_back({ "head_conv1", x });
            ggml_set_output(x);
        }
        x = pp_graph_bn(c, c->graph.graph_ctx, x, c->norm1_w, c->norm1_b, c->norm1_mean, c->norm1_var,
                        c->head_dw.out_ch);
        x = ggml_hardswish(c->graph.graph_ctx, x);
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            c->graph.debug_taps.push_back({ "head_act1", x });
            ggml_set_output(x);
        }
        x = pp_graph_conv(c, c->graph.graph_ctx, x, c->head_pw);
        if (!x) return false;
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            c->graph.debug_taps.push_back({ "head_conv2", x });
            ggml_set_output(x);
        }
        x = pp_graph_bn(c, c->graph.graph_ctx, x, c->norm2_w, c->norm2_b, c->norm2_mean, c->norm2_var,
                        c->head_pw.out_ch);
        x = ggml_hardswish(c->graph.graph_ctx, x);
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
            c->graph.debug_taps.push_back({ "head_act2", x });
            ggml_set_output(x);
        }
        x = ggml_cont(c->graph.graph_ctx, ggml_permute(c->graph.graph_ctx, x, 2, 0, 1, 3));
        // The asymmetric 1x5 head changes the spatial width; derive the token
        // count from the actual element count instead of the pre-padding view.
        const int64_t tokens = ggml_nelements(x) / c->head_pw.out_ch;
        x = ggml_reshape_2d(c->graph.graph_ctx, x, c->head_pw.out_ch, tokens);
        x = pp_graph_linear(c, c->graph.graph_ctx, x, c->fc1_w, c->fc1_b);
        if (!x) return false;
        // The tiny recognizer head is two linear projections with no
        // activation between them (the reference decoder is F.linear twice).
        x = pp_graph_linear(c, c->graph.graph_ctx, x, c->fc2_w, c->fc2_b);
        if (!x) return false;
        c->graph.logits_output = true;
    }
    c->graph.output = x;
    ggml_set_name(x, "ppocrv6_graph_output");
    if (c->graph.logits_output && !ggml_backend_is_cpu(c->graph.backend) && !c->diff &&
        !core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        c->graph.output_ids = pp_graph_ctc_ids(c, c->graph.graph_ctx, x);
    ggml_tensor * result = c->graph.output_ids ? c->graph.output_ids : x;
    ggml_set_output(result);
    ggml_build_forward_expand(c->graph.graph, result);
    ggml_backend_sched_reset(c->graph.sched);
    if (!ggml_backend_sched_alloc_graph(c->graph.sched, c->graph.graph)) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) fprintf(stderr, "ppocrv6 graph allocation failed\n");
        return false;
    }
    c->graph.allocated = true;
    c->graph.ready = true;
    c->graph.width = width;
    c->graph.batch = batch;
    const char * output_kind = c->graph.logits_output ? "logits" : "backbone";
    fprintf(stderr, "ppocrv6: persistent GGML graph ready (%s, %s, %lldx%lldx%lld)\n",
            ggml_backend_name(c->graph.backend), output_kind, (long long)x->ne[0], (long long)x->ne[1],
            (long long)x->ne[2]);
    return true;
}

static bool pp_graph_build(ppocrv6_ocr_context * c, int width, int batch = 1) {
    if (!pp_graph_enabled() || !c->backend) return false;
    batch = std::max(1, batch);
    const uint32_t config = pp_graph_config(c);
    // A weight-format change must invalidate all users before replacing the
    // shared residents. Keep exactly one resident representation per leaf.
    const uint32_t weight_config = config & 3u;
    if (c->graph_weights.configured && c->graph_weights.config != weight_config) {
        pp_graph_dispose(c->graph);
        pp_graph_dispose(c->cached_graph);
        pp_graph_free_residents(c->graph_weights);
    }
    c->graph_weights.config = weight_config;
    c->graph_weights.configured = true;
    const auto matches = [&](const pp_graph_state & plan) {
        return plan.ready && plan.width == width && plan.batch == batch && plan.config == config &&
               plan.backend == c->backend;
    };
    const char * action = "active-hit";
    if (!matches(c->graph)) {
        if (pp_graph_cache_enabled() && c->cached_graph.reusable && matches(c->cached_graph)) {
            std::swap(c->graph, c->cached_graph);
            action = "cache-hit";
        } else {
            if (pp_graph_cache_enabled() && c->graph.reusable &&
                pp_graph_plan_bytes(c->graph) <= pp_graph_cache_budget) {
                pp_graph_dispose(c->cached_graph);
                std::swap(c->graph, c->cached_graph);
            } else {
                pp_graph_dispose(c->graph);
            }
            c->graph.config = config;
            if (!pp_graph_build_new(c, width, batch)) {
                pp_graph_dispose(c->graph);
                return false;
            }
            action = "build";
        }
    }
    pp_graph_trim_cache(c);
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_BENCH"))
        fprintf(stderr, "[ppocrv6-graph-cache] action=%s width=%d batch=%d active_bytes=%zu cached_bytes=%zu residents=%zu\n",
                action, width, batch, pp_graph_plan_bytes(c->graph), pp_graph_plan_bytes(c->cached_graph),
                c->graph_weights.resident.size());
    return true;
}

static bool pp_graph_run_batch(ppocrv6_ocr_context * c, const std::vector<float> & input, std::vector<float> & output,
                               const float *& output_data, int & h, int & w, int batch) {
    output_data = nullptr;
    if (!pp_graph_build(c, w, batch)) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_BENCH"))
            fprintf(stderr, "[ppocrv6-graph-bench] graph unavailable backend=%s\n",
                    c->backend ? ggml_backend_name(c->backend) : "none");
        return false;
    }
    // resize_normalize and the scalar reference use channel-plane storage
    // [C,H,W].  A contiguous ggml tensor shaped [W,H,C,N] has the same byte
    // order: dimension 0 (x), then dimension 1 (y), then channels.  No
    // pixel-interleaving transpose is needed at this backend boundary.
    // pp_graph_build is shape-keyed and rebuilds when the width changes, so
    // this should never fire. It stays as a backstop because the failure it
    // guards is silent and serious: the recognizer now honours PaddleOCR's
    // aspect-preserving width, so a mismatch means writing more input floats
    // than the graph tensor holds, straight off the end of its backend buffer.
    // Falling back to the CPU reference is always safe.
    if ((size_t)ggml_nelements(c->graph.input) != input.size()) {
        if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
            fprintf(stderr, "[ppocrv6-graph] input %zu floats != graph shape %lld; using CPU reference\n", input.size(),
                    (long long)ggml_nelements(c->graph.input));
        pp_graph_dispose(c->graph);
        return false;
    }
    // Reuse each shape's allocation. Reset invalidates tensor storage and
    // requires rebuilding metadata; pp_graph_build does that on shape changes.
    const auto t_alloc0 = std::chrono::steady_clock::now();
    if (!c->graph.allocated) {
        ggml_backend_sched_reset(c->graph.sched);
        if (!ggml_backend_sched_alloc_graph(c->graph.sched, c->graph.graph)) {
            pp_graph_dispose(c->graph);
            return false;
        }
        c->graph.allocated = true;
    }
    const auto t_stage0 = std::chrono::steady_clock::now();
    ggml_backend_tensor_set(c->graph.input, input.data(), 0, input.size() * sizeof(float));
    const auto t_stage1 = std::chrono::steady_clock::now();
    if (c->diff && core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
        std::vector<float> staged(input.size());
        ggml_backend_tensor_get(c->graph.input, staged.data(), 0, staged.size() * sizeof(float));
        const auto report = c->diff->compare("ppocrv6.input", staged.data(), staged.size(), -1);
        fprintf(stderr, "[ppocrv6-graph-diff] staged-input cos=%.6f global=%.6f %s\n", report.cos_min,
                report.cos_global, report.is_pass() ? "PASS" : "FAIL");
    }
    const auto started = std::chrono::steady_clock::now();
    if (ggml_backend_sched_graph_compute(c->graph.sched, c->graph.graph) != GGML_STATUS_SUCCESS) {
        pp_graph_dispose(c->graph);
        return false;
    }
    const auto finished = std::chrono::steady_clock::now();
    if (c->graph.output_ids) {
        output.clear();
        c->graph.token_ids.resize(ggml_nelements(c->graph.output_ids));
        ggml_backend_tensor_get(c->graph.output_ids, c->graph.token_ids.data(), 0,
                                c->graph.token_ids.size() * sizeof(int32_t));
    } else if (c->graph.logits_output && ggml_backend_is_cpu(c->graph.backend) &&
               c->graph.output->buffer && ggml_backend_buffer_is_host(c->graph.output->buffer)) {
        // Decode synchronously before the active graph is computed or reset again.
        // The graph owns this read-only view; no host allocation/copy is needed.
        output.clear();
        output_data = static_cast<const float *>(c->graph.output->data);
    } else {
        output.resize(ggml_nelements(c->graph.output));
        ggml_backend_tensor_get(c->graph.output, output.data(), 0, output.size() * sizeof(float));
        output_data = output.data();
    }
    const auto t_readback1 = std::chrono::steady_clock::now();
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
        for (const auto & tap : c->graph.debug_taps) {
            std::vector<float> values(ggml_nelements(tap.second));
            ggml_backend_tensor_get(tap.second, values.data(), 0, values.size() * sizeof(float));
            fprintf(stderr, "[ppocrv6-graph-tap] %s shape=%lldx%lldx%lldx%lld first=%.7g %.7g %.7g %.7g\n", tap.first,
                    (long long)tap.second->ne[0], (long long)tap.second->ne[1], (long long)tap.second->ne[2],
                    (long long)tap.second->ne[3], values.size() > 0 ? values[0] : 0.0f,
                    values.size() > 1 ? values[1] : 0.0f, values.size() > 2 ? values[2] : 0.0f,
                    values.size() > 3 ? values[3] : 0.0f);
            if (c->diff && tap.second->ne[2] > 1) {
                const int64_t tw = tap.second->ne[0], th = tap.second->ne[1], tc = tap.second->ne[2];
                const char * ref_name = nullptr;
                if (std::strcmp(tap.first, "stem1") == 0) ref_name = "ppocrv6.stem1";
                if (std::strcmp(tap.first, "stem1_pre") == 0) ref_name = "ppocrv6.stem1_pre";
                if (std::strcmp(tap.first, "stem2") == 0) ref_name = "ppocrv6.stem2";
                if (std::strcmp(tap.first, "stage1") == 0) ref_name = "ppocrv6.stage1";
                if (std::strcmp(tap.first, "stage2") == 0) ref_name = "ppocrv6.stage2";
                if (std::strcmp(tap.first, "stage3") == 0) ref_name = "ppocrv6.stage3";
                if (std::strcmp(tap.first, "stage4") == 0) ref_name = "ppocrv6.stage4";
                if (std::strcmp(tap.first, "backbone") == 0) ref_name = "ppocrv6.stage4";
                if (std::strcmp(tap.first, "head_act1") == 0) ref_name = "ppocrv6.head_conv1";
                if (std::strcmp(tap.first, "head_act2") == 0) ref_name = "ppocrv6.head_input";
                if (ref_name) {
                    std::vector<float> token_major;
                    const float * compare_data = values.data();
                    if (std::strcmp(tap.first, "head_act2") == 0) {
                        token_major.resize(values.size());
                        for (int64_t t = 0; t < tw; ++t)
                            for (int64_t ch = 0; ch < tc; ++ch)
                                token_major[(size_t)t * tc + ch] = values[(size_t)ch * tw + t];
                        compare_data = token_major.data();
                    }
                    if (std::strcmp(tap.first, "backbone") == 0) {
                        const auto raw_report = c->diff->compare(ref_name, compare_data, values.size(), -1);
                        fprintf(stderr, "[ppocrv6-graph-diff] %s raw-as-%s cos=%.6f global=%.6f %s\n", tap.first,
                                ref_name, raw_report.cos_min, raw_report.cos_global,
                                raw_report.is_pass() ? "PASS" : "FAIL");
                    }
                    const auto report = c->diff->compare(ref_name, compare_data, values.size(), -1);
                    fprintf(stderr, "[ppocrv6-graph-diff] %s as %s cos=%.6f global=%.6f %s\n", tap.first, ref_name,
                            report.cos_min, report.cos_global, report.is_pass() ? "PASS" : "FAIL");
                    if (std::strcmp(tap.first, "stem1_pre") == 0 || std::strcmp(tap.first, "stem1") == 0 ||
                        std::strcmp(tap.first, "stem2") == 0) {
                        const auto ref = c->diff->get_f32(ref_name);
                        fprintf(stderr, "[ppocrv6-graph-debug] %s graph=%.7g %.7g %.7g %.7g ref=%.7g %.7g %.7g %.7g\n",
                                tap.first, values.size() > 0 ? values[0] : 0.0f, values.size() > 1 ? values[1] : 0.0f,
                                values.size() > 2 ? values[2] : 0.0f, values.size() > 3 ? values[3] : 0.0f,
                                ref.second > 0 ? ref.first[0] : 0.0f, ref.second > 1 ? ref.first[1] : 0.0f,
                                ref.second > 2 ? ref.first[2] : 0.0f, ref.second > 3 ? ref.first[3] : 0.0f);
                    }
                }
            }
        }
    }
    w = (int)c->graph.output->ne[0];
    h = (int)c->graph.output->ne[1] / std::max(1, batch);
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_BENCH")) {
        // Measure staging, optional allocation, compute and output transfer.
        const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
        fprintf(stderr,
                "[ppocrv6-graph-bench] backend=%s graph_ms=%.3f stage_ms=%.3f alloc_ms=%.3f readback_ms=%.3f "
                "readback_mb=%.6f readback=%s output=%dx%d\n",
                ggml_backend_name(c->graph.backend), ms(started, finished), ms(t_stage0, t_stage1),
                ms(t_alloc0, t_stage0), ms(finished, t_readback1),
                (double)(output.size() * sizeof(float) + c->graph.token_ids.size() * sizeof(int32_t)) /
                    (1024.0 * 1024.0),
                c->graph.output_ids ? "ids" : (output.empty() && output_data ? "host-logits" : "logits"), w, h);
    }
    c->graph.reusable = true;
    pp_graph_trim_cache(c);
    return true;
}

static bool pp_graph_run(ppocrv6_ocr_context * c, const std::vector<float> & input, std::vector<float> & output,
                         const float *& output_data, int & h, int & w) {
    return pp_graph_run_batch(c, input, output, output_data, h, w, 1);
}


// Returns the padded input width, which is NOT fixed. PaddleOCR
// tools/infer/predict_rec.py seeds max_wh_ratio with imgW/imgH (320/48) and
// then grows it to the widest crop in the batch, taking
// imgW = int(imgH * max_wh_ratio). So 320 is a floor: a 520x35 line becomes
// 713 px, not a squeeze. Capping at 320 crushed a 44-character line into 40
// CTC timesteps, which no recognizer can decode. CRISPEMBED_PPOCRV6_FIXED_WIDTH
// restores the old cap for bisection.
static int model_input_width(int w, int h) {
    constexpr int H = 48, W_MIN = 320;
    const bool fixed = core_env::on("CRISPEMBED_PPOCRV6_FIXED_WIDTH");
    const float ratio = w / float(std::max(1, h));
    int W = fixed ? W_MIN : std::max(W_MIN, int(H * std::max(W_MIN / float(H), ratio)));
    // Opt-in narrow-crop experiment (T4): PaddleOCR pads every crop to >=320
    // columns, so an 86x28 price cell wastes >2x its width on gray padding.
    // Production ONNX pipelines run natural content width with floors as low as 32
    // and validates parity on FUNSD; CRISPEMBED_PPOCRV6_WIDTH_FLOOR=<n>
    // (n < 320) tries that here: W = max(n, natural), rounded up to a
    // multiple of 32 to bound the number of distinct graph widths. Default
    // behaviour (floor 320) is bit-unchanged while the flag is unset.
    if (!fixed) {
        if (const char * floor_env = std::getenv("CRISPEMBED_PPOCRV6_WIDTH_FLOOR")) {
            const int wf = std::max(32, std::atoi(floor_env));
            if (wf < W_MIN) {
                const int natural = std::max(wf, int(std::ceil(H * ratio)));
                W = std::min(W, (natural + 31) / 32 * 32);
            }
        }
        // Optional nonstandard width bucketing remains available for diagnostics;
        // official PaddleOCR inference uses the exact batch-derived width.
        int bucket_step = 0;
        if (const char * bucket_env = std::getenv("CRISPEMBED_PPOCRV6_WIDTH_BUCKET"))
            bucket_step = std::atoi(bucket_env);
        if (bucket_step >= 8) W = (W + bucket_step - 1) / bucket_step * bucket_step;
    }
    return W;
}

static int resize_normalize_into(const uint8_t * px, int w, int h, int ch, float * out, int W) {
    constexpr int H = 48;
    std::fill(out, out + (size_t)3 * H * W, 0.0f);
    // The shipped Paddle inference contract is BGR, while the HF processor
    // advertises RGB conversion. Keep BGR as the production default (it is
    // the contract used by our official-source gold archives), but expose an
    // explicit diagnostic switch so the two source formats can be compared
    // without rebuilding the runtime.
    const bool rgb = core_env::on("CRISPEMBED_PPOCRV6_RGB");
    const int rw = std::max(1, std::min(W, int(std::ceil(w * (H / float(std::max(1, h)))))));
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < rw; ++x) {
            // Match PaddleOCR's cv2.INTER_LINEAR pixel-center resize. The
            // resized byte is rounded before the official [-1,1] normalization.
            const float fy = std::max(0.0f, (y + 0.5f) * h / float(H) - 0.5f);
            const float fx = std::max(0.0f, (x + 0.5f) * w / float(rw) - 0.5f);
            const int y0 = std::clamp((int)std::floor(fy), 0, h - 1), y1 = std::clamp(y0 + 1, 0, h - 1);
            const int x0 = std::clamp((int)std::floor(fx), 0, w - 1), x1 = std::clamp(x0 + 1, 0, w - 1);
            const float wy = std::clamp(fy - std::floor(fy), 0.0f, 1.0f);
            const float wx = std::clamp(fx - std::floor(fx), 0.0f, 1.0f);
            for (int c = 0; c < 3; ++c) {
                // stbi_load delivers RGB. The normal path swaps at the model
                // boundary for Paddle's DecodeImage(img_mode=BGR); the
                // diagnostic RGB path preserves the public channel order.
                int sc = ch == 1 ? 0 : (ch >= 3 && !rgb ? (2 - c) : std::min(c, ch - 1));
                const float a = px[(y0 * w + x0) * ch + sc] * (1 - wx) + px[(y0 * w + x1) * ch + sc] * wx;
                const float b = px[(y1 * w + x0) * ch + sc] * (1 - wx) + px[(y1 * w + x1) * ch + sc] * wx;
                const int sample = std::clamp(static_cast<int>(std::nearbyint(a * (1 - wy) + b * wy)), 0, 255);
                out[c * H * W + y * W + x] = (sample / 255.0f - 0.5f) / 0.5f;
            }
        }
    return W;
}

static int resize_normalize(const uint8_t * px, int w, int h, int ch, std::vector<float> & out) {
    const int W = model_input_width(w, h);
    out.resize((size_t)3 * 48 * W);
    return resize_normalize_into(px, w, h, ch, out.data(), W);
}


static const char * recognize_nchw(ppocrv6_ocr_context * c, const std::vector<float> & input, int * out_len,
                                   int input_w, bool use_graph = true) {
    // Tiny CTC recognizer: use the persistent graph when accepted, otherwise
    // run the scalar stem, backbone and CTC head.
    core_cpu::conv2d_prefs_scope conv_prefs(/*mk=*/true, c->n_threads, &c->conv_runtime);
    std::vector<float> x, y;
    int h = 48, w = input_w;
    std::vector<float> graph_out;
    const float * graph_data = nullptr;
    const bool graph_allowed = use_graph && c->graph_accept_override != 0;
    bool graph_done = graph_allowed && pp_graph_run(c, input, graph_out, graph_data, h, w);
    if (graph_done && c->graph.logits_output && core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG")) {
        const int tokens = h;
        const int classes = w;
        fprintf(stderr, "[ppocrv6-graph-decode] tokens=%d classes=%d vocab=%zu\n", tokens, classes, c->vocab.size());
        for (int t = 0; t < std::min(tokens, 4); ++t) {
            const float * row = graph_data + (size_t)t * classes;
            const int best = int(std::max_element(row, row + classes) - row);
            fprintf(stderr, "[ppocrv6-graph-decode] t=%d best=%d value=%.7g blank=%.7g\n", t, best, row[best], row[0]);
        }
    }
    const bool graph_accept =
        c->graph_accept_override >= 0 ? c->graph_accept_override != 0 : core_env::on("CRISPEMBED_PPOCRV6_GRAPH_ACCEPT");
    if (graph_done && c->graph.logits_output && !graph_accept) {
        fprintf(stderr, "ppocrv6: recognizer graph is diagnostic-only; using CPU reference\n");
        graph_done = false;
        h = 48;
        w = input_w;
    }
    if (graph_done) {
        if (c->graph.logits_output) {
            const int tokens = h;
            const int classes = w;
            pp_graph_decode(c, graph_data, c->graph.output_ids ? c->graph.token_ids.data() : nullptr,
                            tokens, classes, c->result);
            if (out_len) *out_len = (int)c->result.size();
            return c->result.c_str();
        }
        if (graph_done) {
            x.swap(graph_out);
            if (c->diff) {
                // The compact reference archives predate the explicit
                // graph_backbone alias; stage4 is the same tensor at this
                // seam. Prefer the alias when a future archive provides it.
                const char * ref_name =
                    c->diff->has("ppocrv6.graph_backbone") ? "ppocrv6.graph_backbone" : "ppocrv6.stage4";
                auto r = c->diff->compare(ref_name, x.data(), x.size(), -1);
                fprintf(stderr, "[ppocrv6-diff] graph_backbone as %s cos=%.6f %s\n", ref_name, r.cos_min,
                        r.is_pass() ? "PASS" : "FAIL");
            }
        }
    } else {
        x = input;
        for (const auto & s : c->stem) {
            int oh, ow;
            if (!apply_conv(s, x, h, w, y, oh, ow)) return nullptr;
            if (c->diff && s.w == c->stem.front().w) {
                auto r = c->diff->compare("ppocrv6.stem1_pre", y.data(), y.size(), -1);
                fprintf(stderr, "[ppocrv6-diff] stem1_pre cos=%.6f |mine|=%.6g %s\n", r.cos_min,
                        std::sqrt(std::inner_product(y.begin(), y.end(), y.begin(), 0.0)),
                        r.is_pass() ? "PASS" : "FAIL");
            }
            if (s.w == c->stem.front().w) activate(y, false);
            x.swap(y);
            h = oh;
            w = ow;
            if (c->diff) {
                const char * name = s.w == c->stem.front().w ? "ppocrv6.stem1" : "ppocrv6.stem2";
                auto r = c->diff->compare(name, x.data(), x.size(), -1);
                auto refv = c->diff->get_f32(name);
                fprintf(stderr, "[ppocrv6-diff] %s cos=%.6f |mine|=%.6g %s\n", name, r.cos_min,
                        std::sqrt(std::inner_product(x.begin(), x.end(), x.begin(), 0.0)),
                        r.is_pass() ? "PASS" : "FAIL");
            }
        }
    }
    if (!graph_done)
        for (size_t si = 0; si < c->stages.size(); ++si) {
            for (size_t bi = 0; bi < c->stages[si].size(); ++bi) {
                std::vector<float> tap_dw, tap_cm1;
                if (!run_block(c->stages[si][bi], x, h, w, si == 0 && bi == 0 ? &tap_dw : nullptr,
                               si == 0 && bi == 0 ? &tap_cm1 : nullptr))
                    return nullptr;
                if (c->diff && si == 0 && bi == 0) {
                    for (auto pair :
                         { std::pair<const char *, const std::vector<float> *>("ppocrv6.block0_dw", &tap_dw),
                           std::pair<const char *, const std::vector<float> *>("ppocrv6.block0_cm1", &tap_cm1) }) {
                        auto r = c->diff->compare(pair.first, pair.second->data(), pair.second->size(), -1);
                        fprintf(stderr, "[ppocrv6-diff] %s cos=%.6f |mine|=%.6g %s\n", pair.first, r.cos_min,
                                std::sqrt(std::inner_product(pair.second->begin(), pair.second->end(),
                                                             pair.second->begin(), 0.0)),
                                r.is_pass() ? "PASS" : "FAIL");
                    }
                }
            }
            if (c->diff) {
                std::string name = "ppocrv6.stage" + std::to_string(si + 1);
                auto r = c->diff->compare(name, x.data(), x.size(), -1);
                fprintf(stderr, "[ppocrv6-diff] %s cos=%.6f |mine|=%.6g %s\n", name.c_str(), r.cos_min,
                        std::sqrt(std::inner_product(x.begin(), x.end(), x.begin(), 0.0)),
                        r.is_pass() ? "PASS" : "FAIL");
            }
        }
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        fprintf(stderr, "[ppocrv6-cpu-tap] backbone shape=%dx%d first=%.7g %.7g %.7g %.7g\n", h, w,
                x.size() > 0 ? x[0] : 0.0f, x.size() > 1 ? x[1] : 0.0f, x.size() > 2 ? x[2] : 0.0f,
                x.size() > 3 ? x[3] : 0.0f);
    const int pooled_h = std::max(1, h / 3), pooled_w = std::max(1, w / 2);
    std::vector<float> pooled((size_t)c->head_dw.in_ch * pooled_h * pooled_w, 0.0f);
    for (int cc = 0; cc < c->head_dw.in_ch; ++cc)
        for (int yy = 0; yy < pooled_h; ++yy)
            for (int xx = 0; xx < pooled_w; ++xx) {
                float sum = 0.0f;
                for (int ky = 0; ky < 3; ++ky)
                    for (int kx = 0; kx < 2; ++kx) sum += x[cc * h * w + (yy * 3 + ky) * w + xx * 2 + kx];
                pooled[cc * pooled_h * pooled_w + yy * pooled_w + xx] = sum / 6.0f;
            }
    x.swap(pooled);
    h = pooled_h;
    w = pooled_w;
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        fprintf(stderr, "[ppocrv6-cpu-tap] pool shape=%dx%d first=%.7g %.7g %.7g %.7g\n", h, w,
                x.size() > 0 ? x[0] : 0.0f, x.size() > 1 ? x[1] : 0.0f, x.size() > 2 ? x[2] : 0.0f,
                x.size() > 3 ? x[3] : 0.0f);
    std::vector<float> padded((size_t)c->head_dw.in_ch * h * (w + 4), 0.0f);
    for (int cc = 0; cc < c->head_dw.in_ch; ++cc)
        for (int yy = 0; yy < h; ++yy)
            std::memcpy(padded.data() + cc * h * (w + 4) + yy * (w + 4) + 2, x.data() + cc * h * w + yy * w,
                        sizeof(float) * w);
    int oh, ow;
    if (!apply_conv(c->head_dw, padded, h, w + 4, y, oh, ow)) return nullptr;
    bn1d(y, c->head_dw.out_ch, oh * ow, c->norm1_w, c->norm1_b, c->norm1_mean, c->norm1_var);
    hardswish_inplace(y.data(), (int)y.size());
    x.swap(y);
    h = oh;
    w = ow;
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        fprintf(stderr, "[ppocrv6-cpu-tap] head_act1 shape=%dx%d first=%.7g %.7g %.7g %.7g\n", h, w,
                x.size() > 0 ? x[0] : 0.0f, x.size() > 1 ? x[1] : 0.0f, x.size() > 2 ? x[2] : 0.0f,
                x.size() > 3 ? x[3] : 0.0f);
    if (c->diff) {
        auto r = c->diff->compare("ppocrv6.head_conv1", x.data(), x.size(), -1);
        fprintf(stderr, "[ppocrv6-diff] ppocrv6.head_conv1 cos=%.6f |mine|=%.6g %s\n", r.cos_min,
                std::sqrt(std::inner_product(x.begin(), x.end(), x.begin(), 0.0)), r.is_pass() ? "PASS" : "FAIL");
    }
    if (!apply_conv(c->head_pw, x, h, w, y, oh, ow)) return nullptr;
    if (c->diff) {
        auto r = c->diff->compare("ppocrv6.head_conv2_pre", y.data(), y.size(), -1);
        fprintf(stderr, "[ppocrv6-diff] ppocrv6.head_conv2_pre cos=%.6f |mine|=%.6g %s\n", r.cos_min,
                std::sqrt(std::inner_product(y.begin(), y.end(), y.begin(), 0.0)), r.is_pass() ? "PASS" : "FAIL");
    }
    bn1d(y, c->head_pw.out_ch, oh * ow, c->norm2_w, c->norm2_b, c->norm2_mean, c->norm2_var);
    if (c->diff) {
        auto r = c->diff->compare("ppocrv6.head_norm2", y.data(), y.size(), -1);
        fprintf(stderr, "[ppocrv6-diff] ppocrv6.head_norm2 cos=%.6f |mine|=%.6g %s\n", r.cos_min,
                std::sqrt(std::inner_product(y.begin(), y.end(), y.begin(), 0.0)), r.is_pass() ? "PASS" : "FAIL");
    }
    hardswish_inplace(y.data(), (int)y.size());
    x.swap(y);
    h = oh;
    w = ow;
    if (core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG"))
        fprintf(stderr, "[ppocrv6-cpu-tap] head_act2 shape=%dx%d first=%.7g %.7g %.7g %.7g\n", h, w,
                x.size() > 0 ? x[0] : 0.0f, x.size() > 1 ? x[1] : 0.0f, x.size() > 2 ? x[2] : 0.0f,
                x.size() > 3 ? x[3] : 0.0f);
    const int pw = w;
    std::vector<float> seq((size_t)pw * c->head_dw.in_ch);
    for (int t = 0; t < pw; ++t)
        for (int cc = 0; cc < c->head_dw.in_ch; ++cc) seq[t * c->head_dw.in_ch + cc] = x[cc * h * w + t];
    if (c->diff) {
        auto r = c->diff->compare("ppocrv6.head_input", seq.data(), seq.size(), -1);
        fprintf(stderr, "[ppocrv6-diff] ppocrv6.head_input cos=%.6f |mine|=%.6g %s\n", r.cos_min,
                std::sqrt(std::inner_product(seq.begin(), seq.end(), seq.begin(), 0.0)), r.is_pass() ? "PASS" : "FAIL");
    }
    // The graph consumes model tensors directly. Expand the reference head
    // only if a graph cannot run and this CPU path is actually reached.
    if (c->fc1_wf.empty()) {
        c->fc1_wf = to_f32(c->fc1_w);
        c->fc1_bf = to_f32(c->fc1_b);
        c->fc2_wf = to_f32(c->fc2_w);
        c->fc2_bf = to_f32(c->fc2_b);
    }
    c->result.clear();
    std::vector<float> all_logits;
    all_logits.reserve((size_t)pw * c->vocab_size);
    int last = -1;
    for (int t = 0; t < pw; ++t) {
        std::vector<float> hidden(c->hidden), logits(c->vocab_size);
        linear_cpu(seq.data() + t * c->head_dw.in_ch, hidden.data(), c->head_dw.in_ch, c->hidden, c->fc1_wf.data(),
                   c->fc1_bf.data());
        linear_cpu(hidden.data(), logits.data(), c->hidden, c->vocab_size, c->fc2_wf.data(), c->fc2_bf.data());
        all_logits.insert(all_logits.end(), logits.begin(), logits.end());
        int best = int(std::max_element(logits.begin(), logits.end()) - logits.begin());
        if (best > 0 && best != last && best - 1 < (int)c->vocab.size()) c->result += c->vocab[best - 1];
        last = best;
    }
    if (!graph_out.empty() && c->graph.logits_output && core_env::on("CRISPEMBED_PPOCRV6_GRAPH_DEBUG") &&
        graph_out.size() == all_logits.size()) {
        double dot = 0.0, gn = 0.0, cn = 0.0;
        float max_abs = 0.0f;
        for (size_t i = 0; i < all_logits.size(); ++i) {
            dot += double(graph_out[i]) * all_logits[i];
            gn += double(graph_out[i]) * graph_out[i];
            cn += double(all_logits[i]) * all_logits[i];
            max_abs = std::max(max_abs, std::fabs(graph_out[i] - all_logits[i]));
        }
        fprintf(stderr, "[ppocrv6-graph-decode] cpu_cos=%.7f max_abs=%.7g\n", float(dot / (std::sqrt(gn * cn) + 1e-30)),
                max_abs);
    }
    if (c->diff) {
        auto r = c->diff->compare("ppocrv6.logits", all_logits.data(), all_logits.size(), 1);
        fprintf(stderr, "[ppocrv6-diff] logits cos=%.6f |mine|=%.6g |ref|=%.6g %s\n", r.cos_min,
                std::sqrt(std::inner_product(all_logits.begin(), all_logits.end(), all_logits.begin(), 0.0)),
                std::sqrt(std::inner_product(c->diff->get_f32("ppocrv6.logits").first,
                                             c->diff->get_f32("ppocrv6.logits").first +
                                                 c->diff->get_f32("ppocrv6.logits").second,
                                             c->diff->get_f32("ppocrv6.logits").first, 0.0)),
                r.is_pass() ? "PASS" : "FAIL");
    }
    if (out_len) *out_len = (int)c->result.size();
    return c->result.c_str();
}

extern "C" ppocrv6_ocr_context * ppocrv6_ocr_init(const char * path, int n_threads) {
    auto * c = new ppocrv6_ocr_context();
    // Same ignored-parameter bug class as the O13b ppocrv6_det find: the
    // signature declared its thread count anonymously, so every CPU mode of
    // the recognizer (FORCE_CPU scalar, the one-shot CPU pick, the sched's
    // CPU fallback) ran at ggml's default no matter what -t the caller
    // passed. Threading partitions rows without changing any element's
    // reduction order, so output is unchanged.
    c->n_threads = std::max(1, n_threads);
    const bool force_cpu = core_env::on("CRISPEMBED_PPOCRV6_FORCE_CPU");
    c->backend = force_cpu ? ggml_backend_cpu_init() : crispasr_init_gpu_backend_shared();
    if (!c->backend) c->backend = ggml_backend_cpu_init();
    if (c->backend && ggml_backend_is_cpu(c->backend)) ggml_backend_cpu_set_n_threads(c->backend, c->n_threads);
    gguf_context * meta = core_gguf::open_metadata(path);
    if (!meta) {
        delete c;
        return nullptr;
    }
    const std::string variant = core_gguf::kv_str(meta, "ppocrv6.variant", "tiny");
    if (variant != "tiny") {
        core_gguf::free_metadata(meta);
        fprintf(stderr, "ppocrv6: unsupported recognizer variant: %s\n", variant.c_str());
        ppocrv6_ocr_free(c);
        return nullptr;
    }
    c->vocab = core_gguf::kv_str_array(meta, "tokenizer.ggml.tokens");
    c->vocab_size = (int)core_gguf::kv_u32(meta, "ppocrv6.vocab_size", 0);
    // Some GGUF dictionaries omit the trailing space token while vocab_size
    // counts both blank and space; restore it when that two-token gap exists.
    if (c->vocab_size == (int)c->vocab.size() + 2) c->vocab.push_back(" ");
    if (const char * ref = std::getenv("PPOCRV6_REF")) {
        c->diff = std::make_unique<crispembed_diff::Ref>();
        if (!c->diff->load(ref)) c->diff.reset();
    }
    core_gguf::free_metadata(meta);
    // Keep the GGUF source on the host. Graph residents are uploaded once;
    // uploading this source first would immediately read it back for conversion.
    ggml_backend_t weight_backend = c->backend;
    if (c->backend && !ggml_backend_is_cpu(c->backend)) {
        c->graph_weights.cpu_backend = ggml_backend_cpu_init();
        if (!c->graph_weights.cpu_backend) {
            ppocrv6_ocr_free(c);
            return nullptr;
        }
        weight_backend = c->graph_weights.cpu_backend;
    }
    if (!core_gguf::load_weights(path, weight_backend, "ppocrv6", c->wl, true)) {
        fprintf(stderr, "ppocrv6: failed to load recognizer weights: %s\n", path);
        ppocrv6_ocr_free(c);
        return nullptr;
    }
    if (!map_model(c)) {
        fprintf(stderr, "ppocrv6: recognizer tensor map is incompatible: %s\n", path);
        ppocrv6_ocr_free(c);
        return nullptr;
    }
    return c;
}

extern "C" void ppocrv6_ocr_free(ppocrv6_ocr_context * c) {
    if (!c) return;
    pp_graph_dispose(c->graph);
    pp_graph_dispose(c->cached_graph);
    pp_graph_free_residents(c->graph_weights);
    core_gguf::free_weights(c->wl);
    if (c->graph_weights.cpu_backend) ggml_backend_free(c->graph_weights.cpu_backend);
    if (c->backend) crispasr_free_gpu_backend(c->backend);
    delete c;
}

extern "C" void ppocrv6_ocr_set_graph_accept(ppocrv6_ocr_context * c, int accept) {
    if (c) c->graph_accept_override = accept < 0 ? -1 : (accept != 0 ? 1 : 0);
}

extern "C" const char * ppocrv6_ocr_recognize_raw(ppocrv6_ocr_context * c, const uint8_t * px, int w, int h, int ch,
                                                  int * out_len) {
    if (!c || !px || w <= 0 || h <= 0 || (ch != 1 && ch != 3 && ch != 4)) return nullptr;
    std::vector<float> input;
    const int input_w = resize_normalize(px, w, h, ch, input);
    if (c->diff) {
        auto r = c->diff->compare("ppocrv6.input", input.data(), input.size(), -1);
        fprintf(stderr, "[ppocrv6-diff] input cos=%.6f |mine|=%.6g %s\n", r.cos_min,
                std::sqrt(std::inner_product(input.begin(), input.end(), input.begin(), 0.0)),
                r.is_pass() ? "PASS" : "FAIL");
    }
    return recognize_nchw(c, input, out_len, input_w);
}

extern "C" int ppocrv6_ocr_recognize_raw_batch(ppocrv6_ocr_context * c, const uint8_t * const * pixels,
                                               const int * widths, const int * heights, const int * channels, int count,
                                               char * const * outputs, const int * capacities, int * lengths) {
    if (!c || !pixels || !widths || !heights || !channels || !outputs || !capacities || !lengths || count < 0) return 0;
    std::vector<int> order((size_t)count);
    for (int i = 0; i < count; ++i) {
        order[(size_t)i] = i;
        lengths[i] = 0;
        if (outputs[i] && capacities[i] > 0) outputs[i][0] = '\0';
    }
    std::vector<int> model_widths((size_t)count, 0);
    for (int i = 0; i < count; ++i) {
        if (!pixels[i] || widths[i] <= 0 || heights[i] <= 0 ||
            (channels[i] != 1 && channels[i] != 3 && channels[i] != 4))
            continue;
        model_widths[i] = model_input_width(widths[i], heights[i]);
    }
    // PaddleOCR sorts crops by aspect ratio before forming batches. Keep only
    // indices here so image memory remains bounded to one six-crop batch.
    std::stable_sort(order.begin(), order.end(), [&](int lhs, int rhs) {
        if (model_widths[lhs] == 0 || model_widths[rhs] == 0)
            return model_widths[lhs] != 0 && model_widths[rhs] == 0;
        return widths[lhs] / double(heights[lhs]) < widths[rhs] / double(heights[rhs]);
    });
    order.erase(std::remove_if(order.begin(), order.end(),
                               [&](int index) { return model_widths[index] == 0; }),
                order.end());
    auto copy_output = [&](int i, const char * text, int len) {
        if (!text || !outputs[i] || capacities[i] <= 0) return false;
        const int copied = std::min(std::max(0, len), capacities[i] - 1);
        if (copied > 0) std::memcpy(outputs[i], text, (size_t)copied);
        outputs[i][copied] = '\0';
        lengths[i] = copied;
        return true;
    };
    // Batch graph acceptance follows the single-image graph gate; disabling it
    // keeps the existing scalar per-crop fallback.
    const char * batch_graph_env = std::getenv("CRISPEMBED_PPOCRV6_BATCH_GRAPH");
    const bool graph_accept = c->graph_accept_override >= 0 ? c->graph_accept_override != 0
                                                          : core_env::on("CRISPEMBED_PPOCRV6_GRAPH_ACCEPT");
    const bool batch_graph_enabled = (batch_graph_env ? std::strcmp(batch_graph_env, "0") != 0
                                                      : !core_env::on("CRISPEMBED_PPOCRV6_NO_BATCH_GRAPH")) &&
                                     pp_graph_enabled() && c->graph_accept_override != 0 && graph_accept;
    const bool batch_backend_ok =
        c->backend && (ggml_backend_is_cpu(c->backend) || !core_env::on("CRISPEMBED_PPOCRV6_BATCH_GRAPH_CPU_ONLY"));
    if (batch_graph_enabled && !batch_backend_ok && core_env::on("CRISPEMBED_PPOCRV6_BENCH"))
        fprintf(stderr, "[ppocrv6-batch-graph] backend=%s action=scalar-fallback reason=cpu-only-gate\n",
                c->backend ? ggml_backend_name(c->backend) : "none");
    int max_batch = std::max(1, pp_graph_max_regions());
    // Preserve the legacy knob as an additional upper bound.
    if (const char * limit = std::getenv("CRISPEMBED_PPOCRV6_BATCH_MAX"))
        max_batch = std::min(max_batch, std::max(1, std::atoi(limit)));
    int completed = 0;
    constexpr size_t paddle_batch_size = 6;
    for (size_t batch_start = 0; batch_start < order.size(); batch_start += paddle_batch_size) {
        const size_t batch_end = std::min(order.size(), batch_start + paddle_batch_size);
        int width = 320;
        for (size_t k = batch_start; k < batch_end; ++k)
            width = std::max(width, model_widths[order[k]]);
        if (width <= 0) continue;

        for (size_t group_start = batch_start; group_start < batch_end; group_start += (size_t)max_batch) {
            const size_t group_end = std::min(batch_end, group_start + (size_t)max_batch);
            const int group_count = static_cast<int>(group_end - group_start);
            const size_t input_stride = (size_t)3 * 48 * width;
            std::vector<float> batch_input(input_stride * static_cast<size_t>(group_count));
            for (int member = 0; member < group_count; ++member) {
                const int i = order[group_start + static_cast<size_t>(member)];
                resize_normalize_into(pixels[i], widths[i], heights[i], channels[i],
                                      batch_input.data() + input_stride * static_cast<size_t>(member), width);
            }

            bool fused = batch_graph_enabled && batch_backend_ok && group_count > 1;
            std::vector<float> fused_output;
            const float *fused_data = nullptr;
            int tokens = 0, classes = width;
            if (fused) {
                fused = pp_graph_run_batch(c, batch_input, fused_output, fused_data, tokens, classes, group_count);
                const size_t expected = static_cast<size_t>(tokens) * group_count;
                fused = fused && tokens > 0 && classes > 0 &&
                        (c->graph.output_ids ? c->graph.token_ids.size() == expected
                                             : fused_data && static_cast<size_t>(ggml_nelements(c->graph.output)) >= expected * classes);
                if (!fused) pp_graph_dispose(c->graph);
                if (core_env::on("CRISPEMBED_PPOCRV6_BENCH"))
                    fprintf(stderr,
                            "[ppocrv6-batch-graph] backend=%s width=%d batch=%d action=%s tokens=%d classes=%d\n",
                            c->backend ? ggml_backend_name(c->backend) : "none", width, group_count,
                            fused ? "fused" : "scalar-fallback", tokens, classes);
            }

            for (int member = 0; member < group_count; ++member) {
                const int i = order[group_start + static_cast<size_t>(member)];
                std::string text;
                int len = 0;
                bool valid = false;
                if (fused) {
                    const int32_t *ids = c->graph.output_ids
                                             ? c->graph.token_ids.data() + static_cast<size_t>(tokens) * member
                                             : nullptr;
                    const float *logits = ids ? nullptr : fused_data + static_cast<size_t>(tokens) * classes * member;
                    pp_graph_decode(c, logits, ids, tokens, classes, text);
                    len = static_cast<int>(text.size());
                    valid = true;
                } else {
                    std::vector<float> item(batch_input.begin() + input_stride * static_cast<size_t>(member),
                                            batch_input.begin() + input_stride * static_cast<size_t>(member + 1));
                    const char *scalar = recognize_nchw(c, item, &len, width, false);
                    if (scalar) {
                        text.assign(scalar, static_cast<size_t>(std::max(0, len)));
                        valid = true;
                    }
                }
                if (valid && copy_output(i, text.c_str(), len)) ++completed;
            }
        }
    }
    return completed;
}

extern "C" const char * ppocrv6_ocr_recognize(ppocrv6_ocr_context * c, const float * px, int w, int h, int * out_len) {
    if (!c || !px) return nullptr;
    std::vector<uint8_t> u((size_t)w * h);
    for (size_t i = 0; i < u.size(); ++i) u[i] = (uint8_t)std::clamp(int(px[i] * 255.0f + 0.5f), 0, 255);
    return ppocrv6_ocr_recognize_raw(c, u.data(), w, h, 1, out_len);
}
