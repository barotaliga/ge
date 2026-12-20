// The surface's native-presenter route (surface.hpp § THE NATIVE PRESENTER): the frame Dawn drew
// into an RGBA8 texture of the window's size (RGBA16Float for HDR, its texels kept as they are),
// taken to the Vulkan side device (a shared image where the two share, a host copy where not) and
// shown by the side's own swap chain.
//
// ge:summary The window surface's frames shown by the Vulkan side device's swap chain (M105m)
// ge:keywords gpu surface native-presenter present_by_side side-path swapchain host-copy
// ge:keywords shared-image write_image drop_presenter resize low-latency reflex anti-lag
// ge:keywords hdr scrgb rgba16float take_bytes
// ge:skill gpu
// ge:test tests/gpu_surface_side_test.cpp
#include <span>

#include "core/output.hpp"
#include "gpu/surface.hpp"

namespace ge::gpu {

namespace out = core::output;

struct Surface::SideRoute {
  VulkanSide* side = nullptr;
  platform::NativeWindow window;
  bool low_latency = false;
  bool shared = false;  // the route: a shared image, else the host copy
  bool hdr = false;     // an RGBA16Float frame on a side HDR image, scRGB where the window has it
  VulkanSide::ImageId image = 0;
  VulkanSide::PresenterId presenter = 0;
  uint32_t width = 0, height = 0;  // what the image and swap chain were made at
  bool vsync = true;
  wgpu::Texture frame;          // what Dawn draws into
  Readback readback;            // host copy: the frame read back
  std::vector<uint8_t> texels;  // host copy: its texels as stored, reused each frame
};

Surface::Surface() = default;
Surface::~Surface() {
  if (side_) {
    side_->side->drop_presenter(side_->presenter);
    side_->side->drop_image(side_->image);
  }
}
Surface::Surface(Surface&&) noexcept = default;
Surface& Surface::operator=(Surface&&) noexcept = default;

VulkanSide::PresenterId Surface::side_presenter() const { return side_ ? side_->presenter : 0; }

bool Surface::present_by_side(Device& device, VulkanSide& side,
                              const platform::NativeWindow& window, bool low_latency,
                              std::string* why, bool hdr_frame) {
  if (!side.can_present()) {
    *why = "This graphics driver cannot show frames through the side device.";
    return false;
  }
  if (surface_) surface_.Unconfigure();  // the window takes one swap chain at a time
  side_ = std::make_unique<SideRoute>();
  side_->side = &side;
  side_->window = window;
  side_->low_latency = low_latency;
  side_->shared = side.can_share(device);
  side_->hdr = hdr_frame || hdr();
  device_ = &device;
  format_ = side_->hdr ? wgpu::TextureFormat::RGBA16Float : wgpu::TextureFormat::RGBA8Unorm;
  device.shown.format = side_->hdr ? "RGBA16Float" : "RGBA8Unorm";
  side_configure();
  return true;
}

void Surface::side_configure() {
  SideRoute& r = *side_;
  if (width_ == 0 || height_ == 0) return;  // minimised: made again at the next size
  if (r.presenter != 0 && r.width == width_ && r.height == height_ && r.vsync == vsync_) return;
  r.side->drop_presenter(r.presenter);
  r.side->drop_image(r.image);
  r.presenter = 0;
  r.width = width_;
  r.height = height_;
  r.vsync = vsync_;
  std::string why;
  r.image =
      r.side->make_image(width_, height_, &why, r.hdr ? SideImageUse::hdr : SideImageUse::draw);
  if (r.image != 0) {
    r.presenter =
        r.side->make_presenter(r.window, width_, height_, vsync_, &why, r.hdr, r.low_latency);
  }
  if (r.presenter == 0) {
    out::error("gpu: the side device's swap chain could not be made (" + why +
               "); frames are skipped until the window changes size; skill: gpu.");
  }
  wgpu::TextureDescriptor desc{};
  desc.label = "ge.surface.side_frame";
  desc.size = {width_, height_, 1};
  desc.format = format_;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc |
               wgpu::TextureUsage::TextureBinding;
  r.frame = device_->device.CreateTexture(&desc);
}

bool Surface::side_acquire() {
  if (side_->presenter == 0) return false;
  current_ = side_->frame;
  return true;
}

void Surface::side_present(std::vector<uint8_t>* shown) {
  SideRoute& r = *side_;
  Device& device = *device_;
  std::string why;
  bool ok = true;
  if (r.shared) {  // Dawn copies its frame into the side image's memory, then gives it back
    const wgpu::Texture t = r.side->share(r.image, device, &why);
    ok = static_cast<bool>(t);
    if (ok) {
      wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
      wgpu::TexelCopyTextureInfo src{};
      src.texture = r.frame;
      wgpu::TexelCopyTextureInfo dst{};
      dst.texture = t;
      const wgpu::Extent3D size{r.width, r.height, 1};
      encoder.CopyTextureToTexture(&src, &dst, &size);
      const wgpu::CommandBuffer commands = encoder.Finish();
      device.queue.Submit(1, &commands);
      ok = r.side->give_back(r.image, device, &why);
    }
  } else {  // the host copy: read back, written into the side image
    wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
    r.readback.copy(device, encoder, frame_target());
    const wgpu::CommandBuffer commands = encoder.Finish();
    device.queue.Submit(1, &commands);
    r.readback.request(device);
    r.readback.wait_mapped(device);
    r.readback.take_bytes(r.texels);
    ok = r.side->write_image(r.image, std::span<const uint8_t>(r.texels), &why);
  }
  ok = ok && r.side->present(r.presenter, r.image, &why, shown);
  if (!ok) out::error("gpu: the side device could not show the frame (" + why + "); skill: gpu.");
}

}  // namespace ge::gpu
