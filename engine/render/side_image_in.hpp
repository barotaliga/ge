// A SIDE IMAGE IN DAWN'S FRAME, ON ANY DRIVER (M105l, M105m): what the native side device drew
// (a mesh-shader pass's colour, its depth as R32F, a compute pass's output) taken into Dawn's frame
// as a texture. Where the two devices share images (`VulkanSide::can_share`) it is the shared
// texture itself (`share`, then `give_back` once Dawn's frame has read it): no copy. Where they
// cannot (lavapipe, a driver with no exportable semaphores) the side's pixels are read back and
// written into a Dawn texture of the image's format: a stall each frame, so the fallback that
// proves the frame composes, never the fast path.
//
// Formats by use: draw and compute RGBA8Unorm, hdr RGBA16Float, depth R32Float, motion RG16Float.
//
//   SideImageIn in;
//   wgpu::Texture t = take_side_image(device, side, image, w, h, SideImageUse::depth, in, &why);
//   ... record and submit the frame's passes reading `t` (copy_side_depth, a copy, a sample) ...
//   return_side_image(device, side, image, in, &why);
//
// ge:summary A side device's image taken into Dawn's frame: the shared texture, or a host copy
// ge:keywords render side-path native-side-path shared-image host-copy take_side_image vulkan
// ge:keywords return_side_image mesh-shaders meshlets depth-copy compose
// ge:skill render gpu
// ge:test tests/render_meshlet_draw_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/native_caps.hpp"
#include "gpu/native/vulkan_side.hpp"

namespace ge::render {

struct SideImageIn {
  wgpu::Texture texture;  // host copy: Dawn's texture, made at the first take, kept after
  uint32_t width = 0, height = 0;
  gpu::SideImageUse use = gpu::SideImageUse::draw;
  bool shared = false;         // this take went through the shared texture (give it back)
  std::vector<uint8_t> bytes;  // host copy: the pixels read back, reused each frame
};

// The texture format Dawn sees a side image of `use` as.
wgpu::TextureFormat side_image_format(gpu::SideImageUse use);

// `image` (`width` by `height`, made for `use`) as a Dawn texture the frame can sample or copy
// from. A null texture with `why` when the side device cannot hand it over either way.
wgpu::Texture take_side_image(gpu::Device& device, gpu::VulkanSide& side,
                              gpu::VulkanSide::ImageId image, uint32_t width, uint32_t height,
                              gpu::SideImageUse use, SideImageIn& in, std::string* why);

// After the submit that read it: the shared image given back to the side device for its next
// draw; nothing on the host-copy route.
bool return_side_image(gpu::Device& device, gpu::VulkanSide& side, gpu::VulkanSide::ImageId image,
                       SideImageIn& in, std::string* why);

}  // namespace ge::render
