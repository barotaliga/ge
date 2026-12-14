// A vendor's upscaler on the native Vulkan side device (VulkanSide::upscale, M105k), proven with a
// stand-in vendor registered here (no vendor's SDK runs on a software GPU): the side device hands
// it the frame's four images whole, in the general layout, with their formats, sizes, jitter and
// motion scale, and what it records into the command buffer (a clear of the output) is what the
// output holds after. Frames the vendor cannot take are refused before it is called, and a vendor
// that is not running is refused by name.
//
// ge:summary Tests for a frame upscaled by a vendor's upscaler on the Vulkan side device
// ge:keywords test gpu native-side-path vulkan vendor-upscaler upscale dlss side-upscale motion
// ge:skill gpu testing
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vendor_upscaler.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu_support.hpp"

#if __has_include(<vulkan/vulkan_core.h>)
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#define GE_TEST_HAS_VULKAN 1
#endif

namespace {

#if defined(GE_TEST_HAS_VULKAN)

// The stand-in vendor: clears the output to a colour made of the frame's jitter, and keeps the
// frame it was given.
PFN_vkCmdClearColorImage g_clear = nullptr;
ge::gpu::VendorFrameVk g_seen;
int g_calls = 0;

void probe_extensions(std::vector<std::string>&, std::vector<std::string>&) {}
bool probe_open(void*, void*, void* device, void*, void* gdpa, std::string&) {
  const auto get = reinterpret_cast<PFN_vkGetDeviceProcAddr>(gdpa);
  g_clear = reinterpret_cast<PFN_vkCmdClearColorImage>(
      get(static_cast<VkDevice>(device), "vkCmdClearColorImage"));
  return g_clear != nullptr;
}
bool probe_evaluate(void*, void* cb, const ge::gpu::VendorFrameVk& frame, std::string&) {
  g_seen = frame;
  g_calls++;
  VkClearColorValue c{};
  c.float32[0] = frame.jitter[0];
  c.float32[1] = frame.jitter[1];
  c.float32[2] = 0;
  c.float32[3] = 1;
  const VkImageSubresourceRange whole{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  g_clear(static_cast<VkCommandBuffer>(cb), static_cast<VkImage>(frame.output.image),
          VK_IMAGE_LAYOUT_GENERAL, &c, 1, &whole);
  return true;
}
void probe_close(void*) {}

constexpr ge::gpu::VendorUpscalerVk kProbe{"test-probe", probe_extensions, probe_open,
                                           probe_evaluate, probe_close};

#endif

}  // namespace

TEST(a_vendor_upscaler_gets_the_frame_and_writes_the_output) {
#if defined(GE_TEST_HAS_VULKAN)
  static const bool registered = [] {
    ge::gpu::register_vendor_upscaler(&kProbe);
    return true;
  }();
  (void)registered;
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side) {
    CHECK(!why.empty());
    return;
  }
  CHECK_MSG(side->caps().vendor_upscalers.find("test-probe") != std::string::npos,
            side->caps().vendor_upscalers);
  using Use = ge::gpu::SideImageUse;
  const auto colour = side->make_image(8, 6, &why, Use::draw);
  const auto depth = side->make_image(8, 6, &why, Use::depth);
  const auto motion = side->make_image(8, 6, &why, Use::motion);
  const auto output = side->make_image(16, 12, &why, Use::compute);
  CHECK_MSG(colour && depth && motion && output, why);
  ge::gpu::SideUpscale job;
  job.colour = colour;
  job.depth = depth;
  job.motion = motion;
  job.output = output;
  job.jitter[0] = 1.0f;  // the stand-in clears the output to (jitter x, jitter y, 0)
  job.jitter[1] = 0.0f;
  job.motion_scale[0] = 2.0f;
  job.motion_scale[1] = -2.0f;
  job.reset = true;
  CHECK_MSG(side->upscale("test-probe", job, &why), why);
  CHECK(g_calls == 1);
  CHECK(g_seen.colour.width == 8 && g_seen.colour.height == 6);
  CHECK(g_seen.output.width == 16 && g_seen.output.height == 12);
  CHECK(g_seen.colour.format == VK_FORMAT_R8G8B8A8_UNORM && !g_seen.hdr);
  CHECK(g_seen.depth.format == VK_FORMAT_R32_SFLOAT);
  CHECK(g_seen.motion.format == VK_FORMAT_R16G16_SFLOAT);
  CHECK(g_seen.colour.view != nullptr && g_seen.output.view != nullptr);
  CHECK(g_seen.motion_scale[0] == 2.0f && g_seen.motion_scale[1] == -2.0f && g_seen.reset);
  std::vector<uint8_t> rgba;
  CHECK_MSG(side->read_back(output, &rgba, &why), why);
  CHECK(rgba.size() == size_t{16} * 12 * 4);
  if (rgba.size() == size_t{16} * 12 * 4) {
    const size_t last = rgba.size() - 4;
    CHECK(rgba[0] == 255 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 255);
    CHECK(rgba[last] == 255 && rgba[last + 1] == 0 && rgba[last + 2] == 0);
  }

  // Refused before the vendor is called: a drawn output (no storage writes), sizes that differ,
  // and a vendor that is not running here.
  ge::gpu::SideUpscale bad = job;
  bad.output = colour;
  CHECK(!side->upscale("test-probe", bad, &why) && why.find("output") != std::string::npos);
  const auto small_motion = side->make_image(4, 3, &why, Use::motion);
  bad = job;
  bad.motion = small_motion;
  CHECK(!side->upscale("test-probe", bad, &why) && why.find("same size") != std::string::npos);
  bad = job;
  bad.depth = colour;
  CHECK(!side->upscale("test-probe", bad, &why) && why.find("depth") != std::string::npos);
  CHECK(!side->upscale("no-such-vendor", job, &why) &&
        why.find("no-such-vendor") != std::string::npos);
  CHECK(g_calls == 1);
#endif
}
