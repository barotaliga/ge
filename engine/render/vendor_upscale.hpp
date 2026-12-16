// A VENDOR'S UPSCALER IN THE FRAME (M105k; docs/rendering.md § Anti-aliasing and resolution): on a
// GPU whose vendor's upscaler runs on the side device (NVIDIA's DLSS on Linux's Vulkan side device
// and Windows's Direct3D 12 one, Intel's XeSS on Windows's, in a build that fetched their SDKs:
// gpu/native/vendor_upscaler.hpp), the frame's upscale by it in place of the
// TAA-U resolve. The scene renders at the render size with the TAA jitter as for TAA-U; this pass
// hands the upscaler the colour, the depth (reversed-z) and the motion, and reads its output at
// the output size, which the post pass reads as it would `taa_output`.
//
// THE FRAME IN TWO SUBMITS, since the upscaler runs on the side device between Dawn's work (the
// same shape as MetalFX's, render/metalfx.hpp):
//
// 1. `encode_vendor_upscale_inputs`, in the frame's encoder after the opaque passes and the sky:
//    the hdr target copied into the shared colour image, the depth written into the shared R32F
//    image and the motion's rg into the shared RG16F image.
// 2. The caller finishes and submits that encoder, then calls `run_vendor_upscale`: the images come
//    back from Dawn (the side path waits on Dawn's fences), the upscaler scales the frame, and
//    every image is handed to Dawn again behind the side path's fence.
// 3. The caller's next encoder reads `vendor_upscale_output` (the post pass).
//
// Where the build has no side path for it, the program links no vendor's upscaler, this one does
// not run on the GPU, or the side path cannot share images with Dawn (lavapipe: no shared
// semaphores), `create_vendor_upscale` answers false with the reason and the caller keeps TAA-U.
//
// ge:summary A vendor's upscaler (DLSS, XeSS) in the frame: inputs shared, two submits, the output
// ge:keywords render dlss xess vendor-upscaler upscale super-resolution native-side-path vulkan
// ge:keywords d3d12 taa-u vendor-side
// ge:keywords create_vendor_upscale encode_vendor_upscale_inputs run_vendor_upscale jitter
// ge:keywords vendor_upscale_output reset_vendor_upscale create_vendor_upscale_pack
// ge:skill render
// ge:test tests/render_vendor_upscale_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "gpu/device.hpp"
#include "gpu/native/d3d12_side.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

// The side device the vendors' upscalers open on: Direct3D 12's on Windows, Vulkan's elsewhere.
#if defined(_WIN32)
using VendorSide = gpu::D3D12Side;
#else
using VendorSide = gpu::VulkanSide;
#endif

struct VendorUpscale {
  std::string vendor;  // "dlss", "xess": a name the side device's `caps().vendor_upscalers` lists
  std::unique_ptr<VendorSide> side;
  VendorSide::ImageId colour = 0, depth = 0, motion = 0, output = 0;
  wgpu::Texture colour_t, depth_t, motion_t, output_t;  // Dawn's textures over the images
  wgpu::TextureView depth_view, motion_view, output_view;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;  // the frame's depth and motion targets, read by the pack
  uint32_t p_pack = 0;
  uint32_t in_width = 0, in_height = 0;    // the render size
  uint32_t out_width = 0, out_height = 0;  // the output size
  bool reset = true;
};

// The side device and the pack's pipeline (added to the manifest) for `vendor`. False with `why`
// where it cannot run here (no side path, the vendor not linked or not running on this GPU,
// no shared images with fences).
bool create_vendor_upscale(gpu::Device& device, gpu::PipelineSet& pipelines, VendorUpscale& up,
                           const std::string& vendor, std::string* why);
// The pack's layout and pipeline alone (`create_vendor_upscale` makes them; a test on any adapter
// packs into textures of its own: `depth_t`, `motion_t` and their views).
void create_vendor_upscale_pack(gpu::Device& device, gpu::PipelineSet& pipelines,
                                VendorUpscale& up);
// The pack's group over the frame's depth and motion targets.
void bind_vendor_upscale_targets(gpu::Device& device, VendorUpscale& up,
                                 const FrameTargets& targets);
// The shared images for `targets` (the render size) and the output's size, all handed to Dawn;
// again after a resize. Resets. False with `why` when the side path cannot make or share them.
bool create_vendor_upscale_targets(gpu::Device& device, VendorUpscale& up,
                                   const FrameTargets& targets, uint32_t output_width,
                                   uint32_t output_height, std::string* why);
// Start the history over at the next frame (a cut).
void reset_vendor_upscale(VendorUpscale& up);
// The inputs written into the shared images, in the frame's encoder ("upscale.pack").
void encode_vendor_upscale_inputs(VendorUpscale& up, const gpu::PipelineSet& pipelines,
                                  FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                                  const FrameTargets& targets);
// After the encoder above was submitted: the upscaler scales the frame drawn with `jitter_px`
// (render pixels, x right, y down: `taa_jitter`'s). False with `why` when the side path or the
// upscaler fails; the output then holds the last frame.
bool run_vendor_upscale(gpu::Device& device, VendorUpscale& up, const double jitter_px[2],
                        std::string* why);
// The scaled frame at the output size (RGBA16F, linear light): what the post pass reads.
const wgpu::TextureView& vendor_upscale_output(const VendorUpscale& up);

}  // namespace ge::render
