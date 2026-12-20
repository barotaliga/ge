// The frame on the native presenter: the shared route (a copy in Dawn's queue into the shared side
// image) or the host-copy route (read back, written into the side image), then presented.
//
// ge:summary The native presenter's two routes for Dawn's frame: shared image or host copy
// ge:keywords render native-presenter side-path present shared-image host-copy write_image
// ge:skill render gpu
// ge:test tests/render_side_present_test.cpp
#include "render/side_present.hpp"

#include <span>

namespace ge::render {

bool make_side_present(gpu::Device& device, gpu::VulkanSide& side,
                       const platform::NativeWindow& window, uint32_t width, uint32_t height,
                       bool vsync, bool low_latency, SidePresent& out, std::string* why) {
  if (!side.can_present()) {
    *why = "This graphics driver cannot show frames through the side device.";
    return false;
  }
  out.side = &side;
  out.width = width;
  out.height = height;
  out.shared = side.can_share(device);
  out.image = side.make_image(width, height, why);
  if (out.image == 0) return false;
  out.presenter = side.make_presenter(window, width, height, vsync, why, false, low_latency);
  return out.presenter != 0;
}

bool present_side(gpu::Device& device, SidePresent& sp, const gpu::Target& frame, std::string* why,
                  std::vector<uint8_t>* shown) {
  if (sp.side == nullptr || sp.presenter == 0) {
    *why = "The side presenter was not made.";
    return false;
  }
  if (frame.width != sp.width || frame.height != sp.height) {
    *why = "The frame is not the size the side presenter was made for.";
    return false;
  }
  const bool rgba = frame.format == wgpu::TextureFormat::RGBA8Unorm;
  const bool bgra = frame.format == wgpu::TextureFormat::BGRA8Unorm;
  if (!rgba && !bgra) {
    *why = "The side presenter shows only 8-bit frames on this route.";
    return false;
  }
  if (sp.shared && rgba) {
    // Shared: Dawn copies its frame into the side image's memory, then gives it back.
    wgpu::Texture t = sp.side->share(sp.image, device, why);
    if (!t) return false;
    wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
    wgpu::TexelCopyTextureInfo src{};
    src.texture = frame.texture;
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = t;
    const wgpu::Extent3D size{sp.width, sp.height, 1};
    encoder.CopyTextureToTexture(&src, &dst, &size);
    wgpu::CommandBuffer commands = encoder.Finish();
    device.queue.Submit(1, &commands);
    if (!sp.side->give_back(sp.image, device, why)) return false;
  } else {
    // Host copy: read back (BGRA swizzled to RGBA by the readback), written into the side image.
    wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
    sp.readback.copy(device, encoder, frame);
    wgpu::CommandBuffer commands = encoder.Finish();
    device.queue.Submit(1, &commands);
    sp.readback.request(device);
    sp.readback.wait_mapped(device);
    sp.readback.take_into(sp.pixels);
    if (!sp.side->write_image(sp.image, std::span<const uint8_t>(sp.pixels.rgba), why)) {
      return false;
    }
  }
  return sp.side->present(sp.presenter, sp.image, why, shown);
}

}  // namespace ge::render
