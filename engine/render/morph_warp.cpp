// The warp of a morph mesh on the CPU (wgsl/warp.wgsl's twin): a point's move, the share at which
// it appears, whether it is drawn; the warp packed for the shaders; and the flakes' pipeline and
// draws.
//
// ge:summary The morph warp's CPU twin, its packing, and the draws of the flakes one is built from
// ge:keywords render morph warp dissolve warp_vertex warp_field warp_cut pack_warp piece chip
// ge:keywords add_flakes draw_morph_flakes flakes assemble construct
// ge:skill render
// ge:test tests/render_assemble_test.cpp
#include <algorithm>
#include <cmath>
#include <cstring>

#include "render/morph.hpp"
#include "render/morph_noise.hpp"

namespace ge::render {

using morph_noise::cell_hash;
using morph_noise::clamp01;
using morph_noise::value_noise;

namespace {

// wgsl/warp.wgsl's `warp_piece`: the number 0..1 of the chip a point (in chips) lies in.
float piece_of(const float p[3]) {
  float base[3], best = 1e9f, id = 0;
  for (int k = 0; k < 3; ++k) base[k] = std::floor(p[k] - 0.5f);
  auto fract = [](float v) { return v - std::floor(v); };
  constexpr float kStrewn[3] = {1, 61, 241};
  for (int i = 0; i < 8; ++i) {
    const float c[3] = {base[0] + static_cast<float>(i & 1),
                        base[1] + static_cast<float>(i >> 1 & 1),
                        base[2] + static_cast<float>(i >> 2)};
    const float h = cell_hash(static_cast<int32_t>(c[0]), static_cast<int32_t>(c[1]),
                              static_cast<int32_t>(c[2]));
    float far = 0;
    for (int k = 0; k < 3; ++k) {
      const float d = p[k] - (c[k] + 0.2f + 0.6f * fract(h * kStrewn[k]));
      far += d * d;
    }
    if (far < best) {
      best = far;
      id = h;
    }
  }
  return fract(id * 97);
}

}  // namespace

void warp_vertex(const MorphWarp& w, float time_s, const float v[3], float out[3]) {
  const float g = 1 - clamp01(w.shown);
  if (g <= 0 || (w.pinch <= 0 && w.shimmer <= 0)) {
    for (int k = 0; k < 3; ++k) out[k] = v[k];
    return;
  }
  // Pinched toward the upright line and stretched up from the feet: a column.
  const float gg = g * g * w.pinch, pinch = 1 - 0.8f * gg, stretch = 1 + 0.6f * gg;
  // Bands that climb it, a few centimetres across at the most.
  const float amp = 0.06f * g * w.shimmer, ph = v[1] * 20 - time_s * 12 + w.seed;
  out[0] = v[0] * pinch + amp * std::sin(ph);
  out[1] = w.low + (v[1] - w.low) * stretch;
  out[2] = v[2] * pinch + amp * std::sin(ph * 1.31f + 1.7f);
}

float warp_field(const MorphWarp& w, const float local[3], float along) {
  const float span = std::max(w.high - w.low, 1e-3f);
  const float up = clamp01((along - w.low) / span);
  if (w.flakes > 0) {  // built from pieces
    float p[3];
    for (int k = 0; k < 3; ++k) p[k] = local[k] * (w.chips / span) + w.seed;
    return 0.45f * piece_of(p) + 0.55f * (1 - up);
  }
  const float n = 0.65f * value_noise(local[0] * 14 + w.seed, local[1] * 14, local[2] * 14) +
                  0.35f * value_noise(local[0] * 31, local[1] * 31 + w.seed, local[2] * 31 + 17);
  // The noise's values gather round a half: spread to 0..1, so the first flecks come early.
  return 0.6f * clamp01((n - 0.2f) / 0.6f) + 0.4f * (1 - up);
}

bool warp_cut(const MorphWarp& w, const float local[3], float along, float* edge) {
  const float s = clamp01(w.shown);
  *edge = 0;
  if (s >= 1) return true;
  const float f = warp_field(w, local, along);
  const float band = w.flakes > 0 ? kPieceEdge : kWarpEdge, cut = s * (1 + band);
  if (f >= cut) return false;
  *edge = clamp01(1 - (cut - f) / band);
  return true;
}

void pack_warp(const MorphWarp& w, float out[16]) {
  // The chips and the flakes in one number: whole chips, and the flakes' share after the point.
  const float pieces =
      w.flakes > 0 ? std::floor(std::max(w.chips, 1.0f)) + 0.99f * clamp01(w.flakes) : 0;
  const float v[16] = {w.shown,   w.low,    w.high,    w.seed,    w.axis[0], w.axis[1],
                       w.axis[2], w.pinch,  w.edge[0], w.edge[1], w.edge[2], w.shimmer,
                       w.ash[0],  w.ash[1], w.ash[2],  pieces};
  std::memcpy(out, v, sizeof v);
}

uint32_t add_flakes(gpu::Device& device, gpu::PipelineSet& pipelines, const char* label,
                    const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout) {
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[1].format = kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_flake";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed z
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = label;
  desc.layout = layout;
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_flake";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

void draw_morph_flakes(const Morph& morph, const wgpu::RenderPipeline& pipeline, FrameRecorder& rec,
                       wgpu::RenderPassEncoder& pass) {
  bool set = false;
  for (uint32_t k = 0; k < morph.solid; ++k) {
    if (morph.staged_flakes[k] == 0) continue;
    if (!set) pass.SetPipeline(pipeline);
    set = true;
    pass.Draw(morph.staged_flakes[k] * 6, 1, 0, k);
    ++rec.current().draws;
  }
}

}  // namespace ge::render
