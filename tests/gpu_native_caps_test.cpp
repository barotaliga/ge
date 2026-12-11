// The native side path's probe (engine/gpu/native/native_caps.hpp): on the GPU Dawn draws on, the
// native API reports what Dawn does not expose, and the modern verdicts follow it; a machine
// without the API says why. On lavapipe (the container's software Vulkan) mesh shaders, every
// shading rate's kind and the sharing extensions are known to be there.
//
// ge:summary Tests for the native side path's probe and the verdicts that read it
// ge:keywords test gpu native-side-path vulkan probe mesh-shaders vrs async-compute
// ge:skill gpu testing
#include <string>

#include "check.hpp"
#include "gpu/modern.hpp"
#include "gpu/native/native_caps.hpp"
#include "gpu_support.hpp"

using ge::gpu::ModernFeature;
using ge::gpu::Support;

TEST(a_probe_that_could_not_look_says_why) {
  ge::gpu::NativeCaps none;
  none.api = "vulkan";
  none.why = "No Vulkan driver is installed.";
  CHECK(ge::gpu::native_line(none) == "vulkan: No Vulkan driver is installed.");
  ge::gpu::ModernInputs in;
  in.backend = "vulkan";
  CHECK(ge::gpu::modern_verdict(in, ModernFeature::mesh_shaders).support == Support::not_built);
}

TEST(a_gpu_without_mesh_shaders_is_not_here_and_one_with_them_waits_on_its_pass) {
  ge::gpu::ModernInputs in;
  in.backend = "vulkan";
  in.native.probed = true;
  in.native.api = "vulkan";
  CHECK(ge::gpu::modern_verdict(in, ModernFeature::mesh_shaders).support == Support::not_here);
  CHECK(ge::gpu::modern_verdict(in, ModernFeature::async_compute).support == Support::not_here);
  in.native.mesh_shaders = in.native.vrs_draw = in.native.async_compute = true;
  const auto mesh = ge::gpu::modern_verdict(in, ModernFeature::mesh_shaders);
  CHECK(mesh.support == Support::not_built);
  CHECK(mesh.why.find("own API") != std::string_view::npos);
  CHECK(ge::gpu::modern_verdict(in, ModernFeature::variable_rate_shading).support ==
        Support::not_built);
}

TEST(the_probe_finds_the_gpu_dawn_draws_on) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  const ge::gpu::NativeCaps caps = ge::gpu::probe_vulkan(d->report.vendor_id, d->report.device_id);
#if defined(GE_TEST_NATIVE_VULKAN)
  CHECK(caps.probed);
#endif
  if (!caps.probed) return;
  CHECK(!caps.device.empty());
  CHECK(ge::gpu::native_line(caps).rfind("vulkan on ", 0) == 0);
  if (d->report.software && caps.device.find("llvmpipe") != std::string::npos) {
    // lavapipe: the side path's development driver has these (Mesa 25).
    CHECK(caps.mesh_shaders);
    CHECK(caps.share_memory);
  }
}
