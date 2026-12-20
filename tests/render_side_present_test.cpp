// The frame on the native presenter (M105m): a frame Dawn cleared shown by the Vulkan side device's
// own swap chain on a headless surface, frame after frame, by whichever route the driver allows
// (on lavapipe the host copy, since it cannot share); the latency calls around it answer; a frame
// of the wrong size or format is refused with a reason. Runs where Dawn draws on Vulkan and the
// driver has headless surfaces (lavapipe in the container); elsewhere it returns at once.
//
// ge:summary Tests for the native presenter showing Dawn's frame (shared or host-copy route)
// ge:keywords test render native-presenter side-path vulkan present host-copy headless-surface
// ge:skill render testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/side_present.hpp"

namespace {

void clear_target(ge::gpu::Device& d, const ge::gpu::Target& t, double r, double g, double b) {
  wgpu::RenderPassColorAttachment c{};
  c.view = t.view;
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
  wgpu::CommandBuffer commands = encoder.Finish();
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

TEST(the_side_presenter_shows_the_frame_dawn_drew) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  ge::render::SidePresent sp;
  CHECK(ge::render::make_side_present(*d, *side, ge::platform::NativeWindow{}, 16, 8, true, true,
                                      sp, &why));
  if (sp.presenter == 0) return;
  if (d->report.software) CHECK(!sp.shared);  // lavapipe has no shared semaphores

  for (const wgpu::TextureFormat format :
       {wgpu::TextureFormat::RGBA8Unorm, wgpu::TextureFormat::BGRA8Unorm}) {
    const ge::gpu::Target frame = ge::gpu::create_target(*d, "frame", 16, 8, format);
    for (int n = 0; n < 3; ++n) {  // round the swap chain, a new colour each frame
      CHECK(side->latency_sleep(sp.presenter, &why));
      const uint8_t r = n == 0 ? 255 : 0, g = n == 1 ? 255 : 0, b = n == 2 ? 255 : 0;
      clear_target(*d, frame, r / 255.0, g / 255.0, b / 255.0);
      std::vector<uint8_t> shown;
      CHECK(ge::render::present_side(*d, sp, frame, &why, &shown));
      CHECK(shown.size() == size_t{16} * 8 * 4);
      CHECK(every_pixel(shown, r, g, b));
    }
  }
}

TEST(the_side_presenter_refuses_a_frame_it_cannot_show) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  ge::render::SidePresent sp;
  CHECK(ge::render::present_side(*d, sp, ge::gpu::Target{}, &why) == false);
  CHECK(!why.empty());
  CHECK(ge::render::make_side_present(*d, *side, ge::platform::NativeWindow{}, 16, 8, false, false,
                                      sp, &why));
  why.clear();
  const ge::gpu::Target small = ge::gpu::create_target(*d, "small", 8, 8);
  CHECK(ge::render::present_side(*d, sp, small, &why) == false);
  CHECK(why.find("size") != std::string::npos);
  why.clear();
  const ge::gpu::Target hdr =
      ge::gpu::create_target(*d, "hdr", 16, 8, wgpu::TextureFormat::RGBA16Float);
  CHECK(ge::render::present_side(*d, sp, hdr, &why) == false);
  CHECK(why.find("8-bit") != std::string::npos);
}
