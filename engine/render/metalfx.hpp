// METALFX IN THE FRAME (M105f; docs/rendering.md § Anti-aliasing and resolution): on Apple GPUs,
// the frame's upscale by MetalFX's temporal scaler on the Metal side device
// (gpu/native/metal_side.hpp) in place of the TAA-U resolve. The scene renders at the render size
// with the TAA jitter as for TAA-U; this pass hands MetalFX the colour, the depth and the motion
// and reads back its output at the output size, which the post pass reads as it would
// `taa_output`.
//
// THE FRAME IN TWO SUBMITS, since MetalFX runs on the side device between Dawn's work:
//
// 1. `encode_metalfx_inputs`, in the frame's encoder after the opaque passes and the sky: the hdr
//    target copied into the shared colour image, the depth packed (an IOSurface holds no depth
//    format) and the motion's rg written into the shared depth and motion images.
// 2. The caller finishes and submits that encoder, then calls `run_metalfx`: the images come back
//    from Dawn (the side path waits on Dawn's fences), MetalFX scales the frame, and every image is
//    handed to Dawn again behind the side path's fence.
// 3. The caller's next encoder reads `metalfx_output` (the post pass).
//
// Where the build has no Metal side path, the GPU no MetalFX temporal scaler, or MetalFX refuses
// the sizes, `create_metalfx` answers false with the reason and the caller keeps TAA-U.
//
// ge:summary MetalFX's temporal scaler in the frame: the inputs shared, the two submits, the output
// ge:keywords render metalfx upscale temporal-scaler native-side-path metal taa-u jitter
// ge:keywords create_metalfx encode_metalfx_inputs run_metalfx metalfx_output reset_metalfx
// ge:keywords create_metalfx_pack bind_metalfx_targets
// ge:skill render
// ge:test tests/render_metalfx_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "gpu/device.hpp"
#include "gpu/native/metal_side.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

struct MetalFx {
  std::unique_ptr<gpu::MetalSide> side;
  gpu::MetalSide::ScalerId scaler = 0;
  gpu::MetalSide::ImageId colour = 0, depth = 0, motion = 0, output = 0;
  wgpu::Texture colour_t, depth_t, motion_t, output_t;  // Dawn's textures over the images
  wgpu::TextureView depth_view, motion_view, output_view;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;  // the frame's depth and motion targets, read by the pack
  uint32_t p_pack = 0;
  uint32_t in_width = 0, in_height = 0;    // the render size
  uint32_t out_width = 0, out_height = 0;  // the output size
  bool reset = true;
};

// The side device and the pack's pipeline (added to the manifest). False with `why` where MetalFX
// cannot run here (no Metal side path, no temporal scaler, no shared textures).
bool create_metalfx(gpu::Device& device, gpu::PipelineSet& pipelines, MetalFx& fx,
                    std::string* why);
// The pack's layout and pipeline alone (`create_metalfx` makes them; a test on any adapter packs
// into textures of its own: `depth_t`, `motion_t` and their views, `colour_t` for the copy).
void create_metalfx_pack(gpu::Device& device, gpu::PipelineSet& pipelines, MetalFx& fx);
// The pack's group over the frame's depth and motion targets.
void bind_metalfx_targets(gpu::Device& device, MetalFx& fx, const FrameTargets& targets);
// The shared images and the scaler for `targets` (the render size) and the output's size, all
// handed to Dawn; again after a resize. Resets. False with `why` when MetalFX refuses the sizes.
bool create_metalfx_targets(gpu::Device& device, MetalFx& fx, const FrameTargets& targets,
                            uint32_t output_width, uint32_t output_height, std::string* why);
// Start the history over at the next frame (a cut).
void reset_metalfx(MetalFx& fx);
// The inputs written into the shared images, in the frame's encoder ("metalfx.pack").
void encode_metalfx_inputs(gpu::Device& device, MetalFx& fx, const gpu::PipelineSet& pipelines,
                           FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                           const FrameTargets& targets);
// After the encoder above was submitted: MetalFX scales the frame drawn with `jitter_px` (render
// pixels, x right, y down: `taa_jitter`'s). False with `why` when the side path fails; the
// output then holds the last frame.
bool run_metalfx(gpu::Device& device, MetalFx& fx, const double jitter_px[2], std::string* why);
// What MetalFX is given as the jitter, per axis, times `taa_jitter`'s: the projection's shift
// itself, in render pixels, y down (measured on a Mac: a pattern finer than the render pixels is
// rebuilt about 7 times closer with this sign than with the other, on both axes).
inline constexpr double kMetalFxJitterSign = 1.0;
// The scaled frame at the output size (RGBA16F, linear light): what the post pass reads.
const wgpu::TextureView& metalfx_output(const MetalFx& fx);

}  // namespace ge::render
