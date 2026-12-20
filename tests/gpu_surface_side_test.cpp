// The window surface on the native presenter (M105m): a surface switched to the Vulkan side
// device's swap chain on a headless window shows the frames drawn into the texture `acquire` hands
// out, frame after frame, by whichever route the driver allows (on lavapipe the host copy); a
// resize remakes the side's swap chain at the new size; the latency calls answer on its presenter.
// Runs where Dawn draws on Vulkan and the driver has headless surfaces (lavapipe in the
// container); elsewhere it returns at once.
//
// ge:summary Tests for the window surface's frames shown by the side device's swap chain
// ge:keywords test gpu surface native-presenter present_by_side side-path headless-surface resize
// ge:skill gpu testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/surface.hpp"
#include "gpu_support.hpp"

namespace {

void clear(ge::gpu::Device& d, const wgpu::TextureView& view, double r, double g, double b) {
  wgpu::RenderPassColorAttachment c{};
  c.view = view;
  c.loadOp = wgpu::LoadOp::Clear;
  c.storeOp = wgpu::StoreOp::Store;
  c.clearValue = {r, g, b, 1.0};
  c.depthSlice = wgpu::kDepthSliceUndefined;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &c;
  wgpu::CommandEncoder encoder = d.device.CreateCommandEncoder();
  wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
  pass.End();
  const wgpu::CommandBuffer commands = encoder.Finish();
  d.queue.Submit(1, &commands);
}

bool every_pixel(const std::vector<uint8_t>& px, uint8_t r, uint8_t g, uint8_t b) {
  if (px.empty()) return false;
  for (size_t i = 0; i + 3 < px.size(); i += 4) {
    if (px[i] != r || px[i + 1] != g || px[i + 2] != b || px[i + 3] != 255) return false;
  }
  return true;
}

}  // namespace

TEST(the_surface_shows_its_frames_through_the_side_devices_swap_chain) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  ge::gpu::Surface surface;
  CHECK(!surface.by_side());
  CHECK(surface.present_by_side(*d, *side, ge::platform::NativeWindow{}, true, &why));
  CHECK(surface.by_side());
  CHECK(surface.format() == wgpu::TextureFormat::RGBA8Unorm);
  surface.configure(*d, 16, 8, true);
  CHECK(surface.side_presenter() != 0);
  for (int n = 0; n < 3; ++n) {  // round the swap chain, a new colour each frame
    CHECK(side->latency_sleep(surface.side_presenter(), &why));
    const wgpu::TextureView view = surface.acquire(*d);
    CHECK(static_cast<bool>(view));
    if (!view) return;
    const uint8_t r = n == 0 ? 255 : 0, g = n == 1 ? 255 : 0, b = n == 2 ? 255 : 0;
    clear(*d, view, r / 255.0, g / 255.0, b / 255.0);
    std::vector<uint8_t> shown;
    surface.present(&shown);
    CHECK(shown.size() == size_t{16} * 8 * 4);
    CHECK(every_pixel(shown, r, g, b));
  }

  // A resize remakes the side's image and swap chain at the new size.
  const ge::gpu::VulkanSide::PresenterId before = surface.side_presenter();
  surface.configure(*d, 32, 16, false);
  CHECK(surface.side_presenter() != 0 && surface.side_presenter() != before);
  CHECK(side->presenter_info(before) == nullptr);  // the old swap chain let go of the window
  const ge::gpu::PresentInfo* info = side->presenter_info(surface.side_presenter());
  CHECK(info != nullptr && info->width == 32 && info->height == 16 && !info->vsync);
  const wgpu::TextureView view = surface.acquire(*d);
  CHECK(static_cast<bool>(view));
  if (!view) return;
  clear(*d, view, 1.0, 1.0, 1.0);
  std::vector<uint8_t> shown;
  surface.present(&shown);
  CHECK(shown.size() == size_t{32} * 16 * 4);
  CHECK(every_pixel(shown, 255, 255, 255));

  // Minimised: no frame to draw.
  surface.configure(*d, 0, 0, false);
  CHECK(!surface.acquire(*d));
  CHECK(d->errors.load() == 0);
}

// An HDR frame: drawn in RGBA16Float, past SDR white kept on an scRGB swap chain and clamped on
// an 8-bit one, whichever the headless window offers.
TEST(an_hdr_frame_goes_through_the_side_swap_chain_unclamped_where_the_window_has_scrgb) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  ge::gpu::Surface surface;
  CHECK(surface.present_by_side(*d, *side, ge::platform::NativeWindow{}, false, &why, true));
  CHECK(surface.hdr());
  CHECK(surface.format() == wgpu::TextureFormat::RGBA16Float);
  surface.configure(*d, 8, 4, true);
  const ge::gpu::PresentInfo* info = side->presenter_info(surface.side_presenter());
  CHECK(info != nullptr);
  const wgpu::TextureView view = surface.acquire(*d);
  CHECK(static_cast<bool>(view));
  if (!view || info == nullptr) return;
  clear(*d, view, 2.0, 0.5, 0.25);  // red twice SDR white
  std::vector<uint8_t> shown;
  surface.present(&shown);
  if (info->colour == ge::gpu::PresentColour::scrgb) {
    CHECK(shown.size() == size_t{8} * 4 * 8);  // half floats: 2.0 is 0x4000, 0.5 is 0x3800
    if (shown.size() >= 8) {
      CHECK(shown[0] == 0x00 && shown[1] == 0x40 && shown[2] == 0x00 && shown[3] == 0x38);
    }
  } else {
    CHECK(shown.size() == size_t{8} * 4 * 4);  // clamped at white, the rest kept
    if (shown.size() >= 4) {
      CHECK(shown[0] == 255 && shown[3] == 255);
      CHECK(shown[1] >= 127 && shown[1] <= 128 && shown[2] >= 63 && shown[2] <= 64);
    }
  }
  CHECK(d->errors.load() == 0);
}
