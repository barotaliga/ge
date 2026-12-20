// A side image taken into Dawn's frame: the shared texture, or read back and written into a Dawn
// texture of the same format.
//
// ge:summary The shared or host-copy route for a side image into Dawn's frame
// ge:keywords render side-path shared-image host-copy take_side_image return_side_image
// ge:skill render gpu
// ge:test tests/render_meshlet_draw_test.cpp
#include "render/side_image_in.hpp"

#include "render/frame.hpp"

namespace ge::render {

wgpu::TextureFormat side_image_format(gpu::SideImageUse use) {
  switch (use) {
    case gpu::SideImageUse::hdr:
      return wgpu::TextureFormat::RGBA16Float;
    case gpu::SideImageUse::depth:
      return wgpu::TextureFormat::R32Float;
    case gpu::SideImageUse::motion:
      return wgpu::TextureFormat::RG16Float;
    case gpu::SideImageUse::draw:
    case gpu::SideImageUse::compute:
      break;
  }
  return wgpu::TextureFormat::RGBA8Unorm;
}

wgpu::Texture take_side_image(gpu::Device& device, gpu::VulkanSide& side,
                              gpu::VulkanSide::ImageId image, uint32_t width, uint32_t height,
                              gpu::SideImageUse use, SideImageIn& in, std::string* why) {
  in.shared = side.can_share(device);
  if (in.shared) return side.share(image, device, why);
  if (!side.read_back(image, &in.bytes, why)) return {};
  const uint32_t texel = use == gpu::SideImageUse::hdr ? 8 : 4;
  if (in.bytes.size() != size_t{width} * height * texel) {
    *why = "The side image is not the size it was taken at.";
    return {};
  }
  if (!in.texture || in.width != width || in.height != height || in.use != use) {
    in.texture = make_texture(device, "side.image_in", width, height, 1, side_image_format(use),
                              wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst |
                                  wgpu::TextureUsage::CopySrc);
    in.width = width;
    in.height = height;
    in.use = use;
  }
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = in.texture;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = width * texel;
  layout.rowsPerImage = height;
  const wgpu::Extent3D size{width, height, 1};
  device.queue.WriteTexture(&dst, in.bytes.data(), in.bytes.size(), &layout, &size);
  return in.texture;
}

bool return_side_image(gpu::Device& device, gpu::VulkanSide& side, gpu::VulkanSide::ImageId image,
                       SideImageIn& in, std::string* why) {
  if (!in.shared) return true;
  in.shared = false;
  return side.give_back(image, device, why);
}

}  // namespace ge::render
