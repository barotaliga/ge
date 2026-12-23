// THE FRAME BETWEEN TWO DRAWN ONES, ON ANY GPU (M105i): the engine's own frame interpolator, four
// compute dispatches in WGSL (render/frame_interp.wgsl), so frame generation runs wherever Dawn
// does: Windows, Linux, and a Mac without MetalFX's interpolator. `render/frame_gen.hpp` is the
// window's half and picks between this and MetalFX's.
//
// It reads what a frame already has: the two finished frames (RGBA8), each one's depth (packed
// into RGBA8, `metalfx_pack.wgsl`) and the newer one's motion. The newer frame's surfaces are
// thrown half their motion back into a field of 2 x 2 pixel cells, nearest first; each made pixel
// then reads both frames along its cell's motion and keeps what each frame's depth says it could
// see. The HUD, which moves with nothing, is told apart by standing still amid motion.
//
// The same input gives the same picture on a GPU however it orders the work: every write that can
// race is an atomic max.
//
// ge:summary Frame interpolator in compute: the frame halfway between two drawn ones, on any GPU
// ge:keywords render frame-generation frame_interp interpolator compute motion-field disocclusion
// ge:keywords windows linux create_frame_interp encode_frame_interp hud overlay
// ge:skill render
// ge:test tests/render_frame_interp_test.cpp
#pragma once

#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/timer.hpp"

namespace ge::render {

struct FrameInterp {
  wgpu::BindGroupLayout layout;
  wgpu::Sampler sampler;
  wgpu::Buffer params, field_depth, field_motion, overlay;
  wgpu::BindGroup groups[2];  // by which of the two slots holds this frame
  uint32_t p_clear = 0, p_depth = 0, p_motion = 0, p_overlay = 0, p_make = 0;
  uint32_t width = 0, height = 0;
  gpu::PassTimer timer;
};

// What it reads and writes, two of each frame's images in turn: slot k's frame and depth.
struct FrameInterpImages {
  wgpu::TextureView frame[2];  // RGBA8Unorm, the finished frames
  wgpu::TextureView depth[2];  // RGBA8Unorm, each frame's packed depth (reversed-z)
  wgpu::TextureView motion;    // RG16Float, this frame's: uv now minus uv last frame
  wgpu::TextureView made;      // RGBA8Unorm with storage usage
};

// The pipelines (added to the manifest), the sampler and the timer.
void create_frame_interp(gpu::Device& device, gpu::PipelineSet& pipelines, FrameInterp& fi);
// The field and the groups for frames of width x height; again after a resize.
void create_frame_interp_targets(gpu::Device& device, FrameInterp& fi,
                                 const FrameInterpImages& images, uint32_t width, uint32_t height);
// The frame between slot 1 - `now`'s and slot `now`'s, into `made`, as one timed compute pass.
void encode_frame_interp(FrameInterp& fi, const gpu::PipelineSet& pipelines,
                         wgpu::CommandEncoder& encoder, uint32_t now);
// Its last GPU time read back, ms (NaN before one has come); asks for the next after a submit.
double take_frame_interp_ms(gpu::Device& device, FrameInterp& fi);

}  // namespace ge::render
