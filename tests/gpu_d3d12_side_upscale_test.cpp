// A vendor's upscaler on the native Direct3D 12 side device (D3D12Side::upscale, M105k), proven
// with a stand-in vendor registered here (no vendor's SDK runs without its GPU): the side device
// hands it the frame's four resources whole, with their formats, sizes, jitter and motion scale,
// and a command list to record into. Frames the vendor cannot take are refused before it is
// called, and a vendor that is not running is refused by name. Off a D3D12 Dawn device the test
// returns at once.
//
// ge:summary Tests for a frame upscaled by a vendor's upscaler on the Direct3D 12 side device
// ge:keywords test gpu native-side-path d3d12 vendor-upscaler upscale dlss xess side-upscale
// ge:skill gpu testing
#include <string>

#include "check.hpp"
#include "gpu/native/d3d12_side.hpp"
#include "gpu/native/vendor_upscaler.hpp"
#include "gpu_support.hpp"

#if defined(_WIN32)
#include <dxgiformat.h>
#endif

namespace {

#if defined(_WIN32)

ge::gpu::VendorFrameD3D12 g_seen;
int g_calls = 0;
bool g_had_list = false;

bool probe_open(void* device, std::string&) { return device != nullptr; }
bool probe_evaluate(void*, void* command_list, const ge::gpu::VendorFrameD3D12& frame,
                    std::string&) {
  g_seen = frame;
  g_calls++;
  g_had_list = command_list != nullptr;
  return true;
}
void probe_close(void*) {}

constexpr ge::gpu::VendorUpscalerD3D12 kProbe{"test-probe", probe_open, probe_evaluate,
                                              probe_close};

#endif

}  // namespace

TEST(a_vendor_upscaler_on_d3d12_gets_the_frame) {
#if defined(_WIN32)
  static const bool registered = [] {
    ge::gpu::register_vendor_upscaler_d3d12(&kProbe);
    return true;
  }();
  (void)registered;
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "d3d12") return;
  std::string why;
  auto side = ge::gpu::D3D12Side::open(*d, &why);
  if (!side) {
    CHECK(!why.empty());
    return;
  }
  CHECK_MSG(side->caps().vendor_upscalers.find("test-probe") != std::string::npos,
            side->caps().vendor_upscalers);
  using Use = ge::gpu::SideImageUse;
  const auto colour = side->make_image(8, 6, &why, Use::hdr);
  const auto depth = side->make_image(8, 6, &why, Use::depth);
  const auto motion = side->make_image(8, 6, &why, Use::motion);
  const auto output = side->make_image(16, 12, &why, Use::hdr);
  CHECK_MSG(colour != 0 && depth != 0 && motion != 0 && output != 0, why);
  ge::gpu::SideUpscale job;
  job.colour = colour;
  job.depth = depth;
  job.motion = motion;
  job.output = output;
  job.jitter[0] = 0.25f;
  job.jitter[1] = -0.25f;
  job.motion_scale[0] = 8.0f;
  job.motion_scale[1] = -6.0f;
  job.reset = true;
  job.depth_inverted = true;
  CHECK_MSG(side->upscale("test-probe", job, &why), why);
  CHECK(g_calls == 1 && g_had_list);
  CHECK(g_seen.colour.width == 8 && g_seen.colour.height == 6);
  CHECK(g_seen.output.width == 16 && g_seen.output.height == 12);
  CHECK(g_seen.colour.format == DXGI_FORMAT_R16G16B16A16_FLOAT && g_seen.hdr);
  CHECK(g_seen.depth.format == DXGI_FORMAT_R32_FLOAT);
  CHECK(g_seen.motion.format == DXGI_FORMAT_R16G16_FLOAT);
  CHECK(g_seen.colour.resource != nullptr && g_seen.output.resource != nullptr);
  CHECK(g_seen.jitter[0] == 0.25f && g_seen.jitter[1] == -0.25f);
  CHECK(g_seen.motion_scale[0] == 8.0f && g_seen.motion_scale[1] == -6.0f);
  CHECK(g_seen.reset && g_seen.depth_inverted);

  // Refused before the vendor is called: a drawn output (no unordered-access writes), sizes that
  // differ, a colour as the depth, and a vendor that is not running here.
  const auto drawn = side->make_image(16, 12, &why, Use::draw);
  ge::gpu::SideUpscale bad = job;
  bad.output = drawn;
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
  CHECK(d->errors.load() == 0);
#endif
}
