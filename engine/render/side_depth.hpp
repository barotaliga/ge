// THE SIDE PASS'S DEPTH IN DAWN'S FRAME (M105n's engine half; docs/rendering.md § Geometry and
// resources): a pass the native side device draws with depth (gpu::SideMeshInputs::depth) writes
// its depth out as an R32F image, 0 at the near plane to 1 at the far, and Dawn takes it as an
// R32Float texture (`VulkanSide::share`). Dawn cannot import a depth format from the side device,
// so this pass carries it over: a full-screen triangle reads each texel and writes it as the
// fragment's depth into a Depth32Float target, so the frame's later passes (Dawn's own geometry,
// particles, fog) test against what the side pass drew. The copy is exact: a float in, the same
// float stored.
//
//   SideDepthCopy copy;  create_side_depth_copy(device, copy);
//   copy_side_depth(device, copy, encoder, shared_r32f_view, frame_depth_view);
//
// ge:summary The side device's depth (R32F) written into a Dawn Depth32Float target, exactly
// ge:keywords render side-path depth frag-depth depth-copy meshlets vulkan shared-image r32float
// ge:skill render gpu
// ge:test tests/render_meshlet_draw_test.cpp
#pragma once

#include "gpu/device.hpp"

namespace ge::render {

struct SideDepthCopy {
  wgpu::BindGroupLayout layout;
  wgpu::RenderPipeline pipeline;
};

// The copy's pipeline (no colour target, depth always written).
void create_side_depth_copy(gpu::Device& device, SideDepthCopy& out);

// Record a pass that writes every texel of `side_depth` (an R32Float view the size of `depth`)
// into `depth` (a Depth32Float view), replacing what it held.
void copy_side_depth(gpu::Device& device, const SideDepthCopy& copy, wgpu::CommandEncoder& encoder,
                     const wgpu::TextureView& side_depth, const wgpu::TextureView& depth);

}  // namespace ge::render
