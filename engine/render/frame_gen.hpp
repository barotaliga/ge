// FRAME GENERATION IN THE WINDOW (M105i): a frame made between every two the game draws, so the
// window shows twice the frames the game draws. Two makers:
//
// - MetalFX's frame interpolator on the Metal side device (gpu/native/metal_side.hpp), where the
//   Mac has one (macOS 26).
// - The engine's own interpolator in compute (render/frame_interp.hpp) everywhere else: Windows,
//   Linux, a Mac without MetalFX's. It runs on Dawn's queue over plain textures.
//
// THE FRAME, as MetalFX in the frame does it (render/metalfx.hpp), at the window's size:
//
// 1. The post pass draws the finished frame into `frame_gen_target` (an RGBA8 image shared with
//    the side device, two of them in turn) instead of the surface; `encode_frame_gen_inputs`, in
//    the same encoder, packs the frame's depth and motion into the shared depth and motion images.
// 2. The caller submits, then calls `run_frame_gen`: the images come back from Dawn, MetalFX makes
//    the frame halfway between the last drawn frame and this one, and every image goes back to
//    Dawn. The engine's own maker does the same in one compute pass on Dawn's queue. It answers
//    whether a made frame is there (none at the first frame or after a reset).
// 3. The caller shows the made frame (`encode_frame_gen_show` with `frame_gen_made` into the
//    surface's texture, then present), waits half a frame, and shows the drawn one the same way
//    with `frame_gen_drawn`.
//
// The frame renders at the window's size (no upscaler before it: the makers' images are all one
// size). A software adapter is refused with the reason, since it draws a frame faster than it
// could make one worth showing; `FrameGenOptions::software` lets tests and labs run it there.
//
// ge:summary Frame generation in the window: a frame made between two drawn ones, and shown
// ge:keywords render frame-generation frame_gen metalfx interpolator native-side-path metal
// ge:keywords create_frame_gen encode_frame_gen_inputs run_frame_gen encode_frame_gen_show
// ge:skill render
// ge:test tests/render_frame_gen_test.cpp
#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>

#include "gpu/device.hpp"
#include "gpu/native/metal_side.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/frame_interp.hpp"

namespace ge::render {

struct FrameGen {
  std::unique_ptr<gpu::MetalSide> side;  // MetalFX's; null: the engine's own maker (`interp`)
  FrameInterp interp;
  bool own = false;            // the engine's own maker makes the frames
  wgpu::Texture own_depth[2];  // its packed depths, one a frame slot
  wgpu::TextureView own_depth_view[2];
  gpu::MetalSide::InterpolatorId interpolator = 0;
  gpu::MetalSide::ImageId frame[2] = {0, 0}, depth = 0, motion = 0, output = 0;
  wgpu::Texture frame_t[2], depth_t, motion_t, output_t;  // Dawn's textures over the images
  wgpu::TextureView frame_view[2], depth_view, motion_view, output_view;
  wgpu::BindGroupLayout pack_layout, show_layout;
  wgpu::BindGroup pack_group;                   // the frame's depth and motion targets
  const gpu::PipelineSet* pipelines = nullptr;  // this frame's, from encode_frame_gen_inputs
  uint32_t p_pack = 0;
  uint32_t p_show = 0;
  wgpu::TextureFormat show_format = wgpu::TextureFormat::BGRA8Unorm;
  uint32_t width = 0, height = 0;
  uint32_t current = 0;   // the frame slot the game draws into now
  bool previous = false;  // whether the other slot holds the last drawn frame
  bool made = false;      // whether `output` holds a made frame
  // The maker's GPU time (MetalFX's command buffers finished since the last run_frame_gen, or the
  // engine's own compute pass), ms;
  // NaN before any has finished. The game renderer's GPU span does not include it.
  double side_gpu_ms = std::numeric_limits<double>::quiet_NaN();
  double side_gpu_sum = 0;  // over the made frames since the last log line
  uint32_t side_gpu_frames = 0;
};

struct FrameGenOptions {
  bool own = false;       // the engine's own maker even where MetalFX's runs (to compare them)
  bool software = false;  // run on a software adapter too (tests, labs)
};
// The maker, the pack and the show pipelines (added to the manifest); `surface_format` is
// what the show pass writes. False with `why` where frame generation cannot run here.
bool create_frame_gen(gpu::Device& device, gpu::PipelineSet& pipelines,
                      wgpu::TextureFormat surface_format, FrameGen& fg, std::string* why,
                      const FrameGenOptions& options = {});
// Which maker `fg` has: "metalfx", "own", or "none" before create_frame_gen succeeds.
std::string_view frame_gen_maker(const FrameGen& fg);
// The pack and show pipelines alone (`create_frame_gen` makes them; a test on any adapter uses
// textures of its own).
void create_frame_gen_passes(gpu::Device& device, gpu::PipelineSet& pipelines,
                             wgpu::TextureFormat surface_format, FrameGen& fg);
// The pack's group over the frame's depth and motion targets. The game keeps the motion for it
// (`FrameTargets::motion_read`): without that every made frame is a blur of its two.
void bind_frame_gen_targets(gpu::Device& device, FrameGen& fg, const FrameTargets& targets);
// The shared images and the interpolator at `targets`' size (the window's), handed to Dawn;
// again after a resize. False with `why` when the maker refuses the size.
bool create_frame_gen_targets(gpu::Device& device, FrameGen& fg, const FrameTargets& targets,
                              std::string* why);
// No made frame between the next drawn frame and the last (a cut, a menu, a resize).
void reset_frame_gen(FrameGen& fg);
// Where the post pass draws this frame (RGBA8, the window's size).
const wgpu::TextureView& frame_gen_target(const FrameGen& fg);
// The depth and motion packed into the shared images, in the frame's encoder ("framegen.pack").
void encode_frame_gen_inputs(FrameGen& fg, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                             wgpu::CommandEncoder& encoder);

// What the interpolator is told of the newer frame.
struct FrameGenView {
  float delta_time = 1.0f / 60.0f;  // seconds between the two drawn frames
  float near_plane = 0.1f, far_plane = 1000.0f;
  float fov_y_degrees = 75.0f, aspect = 16.0f / 9.0f;
};
// After the encoder above was submitted: the frame between the last drawn one and this one made.
// True when there is a made frame to show; false at the first frame, after a reset, or with `why`
// when the side path fails. The drawn frame is ready to show either way.
bool run_frame_gen(gpu::Device& device, FrameGen& fg, const FrameGenView& view, std::string* why);
// The made frame and this frame as drawn, for `encode_frame_gen_show`.
const wgpu::TextureView& frame_gen_made(const FrameGen& fg);
const wgpu::TextureView& frame_gen_drawn(const FrameGen& fg);
// `source` drawn over `target` (the surface's texture; `show_format`), one fragment a pixel.
void encode_frame_gen_show(gpu::Device& device, FrameGen& fg, const gpu::PipelineSet& pipelines,
                           wgpu::CommandEncoder& encoder, const wgpu::TextureView& source,
                           const wgpu::TextureView& target);
// After the drawn frame is shown: the next frame draws into the other slot.
void advance_frame_gen(FrameGen& fg);

}  // namespace ge::render
