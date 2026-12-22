// AMBIENT OCCLUSION (docs/rendering.md § Ambient occlusion, M35e): how much of the sky each
// pixel's surface can see, worked out from the depth target alone, so the sky's light
// (`sky_irradiance`) darkens in the creases the clipmap and the meshes make between them: the
// snow at a trunk's foot, the ground under a hut's eaves, the skier's legs and the snow beside
// his boots, a gully's floor.
//
// One compute pass ("ao") after the depth prepass and before the first colour pass, at HALF the
// render size, ground-truth horizon search over the depth (a few slices round the view ray, a
// few steps out each way along each, the arc between the two horizons integrated against the
// surface's normal, which is rebuilt from the depth itself). Each frame turns the slices and
// shifts the steps by a noise of the pixel and the frame laid out so any 3 x 3 texels hold its
// turns evenly; a second dispatch takes each texel's mean over the 3 x 3 round it whose depth is
// like its own, and the temporal filter averages what is left over the frames.
//
// The target is RGBA16F: r the occlusion (0 open, 1 closed, already times the strength), g the
// depth of the half-size texel it was worked at, so a full-size surface reads the nearest texels
// whose depth is like its own (frame.wgsl's `sky_seen`) and an edge does not bleed one surface's
// shade onto the other. The frame group binds it as its binding 10; with AO off the frame group
// binds the sky's 1 x 1 blank there and `sky_seen` is one dimension query.
//
// APPLIED AFTER THE FACT (`encode_ao_apply`, pass "ao.apply"): a renderer whose colour and depth
// are drawn in one pass (the classic maps', kits/brush) has no depth before its colour for the
// search to read; it runs "ao" after its opaque passes and then multiplies the drawn colour by the
// sky each pixel sees, read as `sky_seen` reads it. That darkens all of a pixel's light, not only
// the sky's: the right look for a world lit by its lightmaps, whose light is all bounced.
//
// TRACED (`create_ao_traced`, M104c): with a world's ray tree (render/trace.hpp) the search is
// swapped for rays (`ao_trace.wgsl`: `kAoRays` short rays a texel over the hemisphere round its
// normal, against the still world and the moving bodies), writing the same target, so the
// smoothing, `sky_seen` and the pass applied after the fact read it unchanged. `Ao::traced`
// picks which runs this frame; both pipelines are made at the load, so it changes live.
//
// What it costs: one full-size depth load for the texel, four for its normal and
// 2 x kAoSlices x kAoSteps along the slices, a half-size texel each, then nine loads to smooth it;
// the far ground's texels, whose radius on screen is under two pixels, stop after the normal.
// A step under 4 pixels reads the full-size depth; a longer one reads the DEPTH CHAIN
// (`ao_depth.wgsl`, the pass's first dispatches): each half-size texel's nearest surface as a
// scale of the near plane's point, at the half, quarter and eighth size, the level picked so its
// texel is at most half the stride. The full-size depth read 80 pixels apart misses the cache on
// every load; the chain's small levels stay in it, and its point is a scale of an affine
// function of the pixel, not a matrix product.
//
// ge:summary Ambient occlusion: a half-size horizon search over the depth, read by the sky's light
// ge:keywords render ambient-occlusion ao gtao horizon-based ssao sky-visibility half-size
// ge:keywords create_ao_pipelines create_ao_targets encode_ao set_ao ao-settings r_ao
// ge:keywords encode_ao_apply create_ao_apply ao-apply no-prepass depth-chain ao-depth
// ge:skill render
// ge:test tests/render_ao_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

inline constexpr uint32_t kAoSlices = 2;  // the slices round the view ray a texel a frame
inline constexpr uint32_t kAoSteps = 4;   // the steps out each way along a slice
inline constexpr uint32_t kAoRays = 4;    // traced: the rays a texel a frame
inline constexpr uint32_t kAoLevels = 3;  // the depth chain's levels: texels of 2, 4, 8 pixels

struct AoSettings {
  double strength = 0;    // the occlusion's share taken off the sky's light, 0..1; 0: off
  double radius_m = 1.5;  // how far from a surface something still shades it, m
};

inline bool ao_on(const AoSettings& s) { return s.strength > 0; }

struct Ao {
  uint32_t width = 0, height = 0;  // half the render size, rounded up
  wgpu::Texture raw, target;       // the search's; smoothed (what the frame group binds)
  wgpu::TextureView raw_view, view;
  wgpu::Buffer params;
  wgpu::BindGroupLayout layout, blur_layout;
  wgpu::BindGroup group, blur_group;
  uint32_t pipeline = 0, p_blur = 0;
  // The depth chain the search's far steps read (`ao_depth.wgsl`): R32F at the half size with
  // `levels` mips, a view and a group to make each.
  wgpu::Texture chain;
  wgpu::TextureView chain_view;
  std::array<wgpu::TextureView, kAoLevels> chain_levels;
  std::array<wgpu::BindGroup, kAoLevels> chain_groups;
  wgpu::BindGroupLayout chain_first, chain_down;  // level 0 off the depth; a level off the last
  uint32_t chain_count = 0, p_chain_first = 0, p_chain_down = 0;
  // The pass applied after the fact (`create_ao_apply`): its layout, its group over the target and
  // the depth, its pipeline (0: not made).
  wgpu::BindGroupLayout apply_layout;
  wgpu::BindGroup apply_group;
  wgpu::Sampler point;  // never filters: what the applied pass gathers its four texels by
  uint32_t p_apply = 0;
  // Traced (`create_ao_traced`): its pipeline (0: not made), the world's ray group it binds as
  // group 1, and whether this frame's search is the traced one.
  uint32_t p_traced = 0;
  wgpu::BindGroup trace_group;
  bool traced = false;
};

// The half size for a render target of `width` x `height`.
void ao_size(uint32_t width, uint32_t height, uint32_t* w, uint32_t* h);
void create_ao_pipelines(gpu::Device& device, gpu::PipelineSet& pipelines, Ao& ao);
// The target for a render size of `width` x `height`, its group over the frame block and the
// depth target. The frame group must then be remade with `ao.view` (sky.hpp's `frame_group`).
void create_ao_targets(gpu::Device& device, Ao& ao, uint32_t width, uint32_t height,
                       const wgpu::Buffer& frame_uniforms, const wgpu::TextureView& depth);
// The strength and the radius, written to the pass's own block.
void set_ao(gpu::Device& device, const Ao& ao, const AoSettings& settings);
// The pass ("ao"): the depth chain, the search, then the smoothing.
void encode_ao(const Ao& ao, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
               wgpu::CommandEncoder& encoder);

// The traced search, made once after `create_ao_pipelines`; it binds `trace` (a world's
// `TraceScene::group`, render/trace.hpp) as its group 1 whenever `ao.traced` is set.
void create_ao_traced(gpu::Device& device, gpu::PipelineSet& pipelines, Ao& ao,
                      const wgpu::BindGroupLayout& trace_layout, const wgpu::BindGroup& trace);

// The pass applied after the fact, made once after `create_ao_pipelines` (its group is then made
// by every `create_ao_targets`).
void create_ao_apply(gpu::Device& device, gpu::PipelineSet& pipelines, Ao& ao);
// The pass ("ao.apply"): the colour in `hdr` (kHdrFormat) times the sky each drawn pixel sees,
// after `encode_ao` this frame; a pixel with no depth is left as it is.
void encode_ao_apply(const Ao& ao, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, const wgpu::TextureView& hdr);

}  // namespace ge::render
