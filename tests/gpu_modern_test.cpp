// The modern features' verdicts (engine/gpu/modern.hpp): each feature has a verdict on every kind
// of machine, a feature a machine lacks says why in a player's words and names its row, and the
// device's own inputs give the same verdicts as the pure function.
//
// ge:summary Tests for the modern GPU features' verdicts on each kind of machine
// ge:keywords test gpu modern-features verdict hdr metalfx bindless resource-table native-side-path
// ge:skill gpu testing
#include <string>

#include "check.hpp"
#include "gpu/modern.hpp"
#include "gpu_support.hpp"

namespace {

using ge::gpu::Feature;
using ge::gpu::ModernFeature;
using ge::gpu::ModernInputs;
using ge::gpu::Support;

ModernInputs machine(std::string_view backend, bool software = false, bool table = false) {
  ModernInputs in;
  in.backend = backend;
  in.software = software;
  in.features.on[static_cast<int>(Feature::resource_table)] = table;
  return in;
}

}  // namespace

TEST(every_feature_has_a_name_a_row_and_a_reason) {
  for (const auto& in :
       {machine("metal"), machine("vulkan", true), machine("d3d12", false, true)}) {
    for (int i = 0; i < ge::gpu::kModernCount; ++i) {
      const auto f = static_cast<ModernFeature>(i);
      const auto v = ge::gpu::modern_verdict(in, f);
      CHECK(ge::gpu::modern_name(f) != "unknown");
      CHECK(v.row.substr(0, 4) == "M105");
      // A feature that does not run says why, as a sentence a player reads.
      if (v.support == Support::yes) {
        CHECK(v.why.empty());
      } else {
        CHECK(!v.why.empty());
        CHECK(v.why.back() == '.');
        CHECK(v.why.find('`') == std::string_view::npos);
      }
    }
  }
}

TEST(metalfx_belongs_to_apple) {
  CHECK(ge::gpu::modern_verdict(machine("vulkan"), ModernFeature::upscale_metalfx)
            .why.find("Apple") != std::string_view::npos);
  CHECK(
      ge::gpu::modern_verdict(machine("metal"), ModernFeature::upscale_metalfx).why.find("Apple") ==
      std::string_view::npos);
}

TEST(metalfx_follows_the_probed_scalers) {
  ModernInputs mac = machine("metal");
  mac.native.probed = true;
  mac.native.api = "metal";
  mac.native.upscaler = "metalfx";
  auto v = ge::gpu::modern_verdict(mac, ModernFeature::upscale_metalfx);
  CHECK(v.support == Support::yes);         // the frame goes through it (render/metalfx.hpp)
  mac.native.upscaler = "metalfx-spatial";  // no temporal scaler on this GPU
  v = ge::gpu::modern_verdict(mac, ModernFeature::upscale_metalfx);
  CHECK(v.support == Support::not_here);
  CHECK(v.why.find("temporal") != std::string_view::npos);
}

TEST(frame_generation_runs_on_every_gpu_and_no_software_adapter) {
  for (const auto& in : {machine("metal"), machine("vulkan"), machine("d3d12")}) {
    const auto v = ge::gpu::modern_verdict(in, ModernFeature::frame_generation);
    CHECK(v.support == Support::yes);
    CHECK(v.setting == "vid_framegen");
  }
  CHECK(ge::gpu::modern_verdict(machine("vulkan", true), ModernFeature::frame_generation).support ==
        Support::not_here);
}

TEST(the_vendors_latency_modes_follow_the_driver) {
  for (const std::string_view backend : {"vulkan", "d3d12"}) {
    ModernInputs in = machine(backend);
    in.native.probed = true;
    CHECK(ge::gpu::modern_verdict(in, ModernFeature::vendor_sdks).support == Support::not_here);
    in.native.latency = "reflex";
    CHECK(ge::gpu::modern_verdict(in, ModernFeature::vendor_sdks).support ==
          (backend == "vulkan" ? Support::at_window : Support::yes));
  }
}

TEST(what_no_pass_uses_says_so_where_the_gpu_has_it) {
  ModernInputs in = machine("vulkan");
  in.native.probed = true;
  for (const auto f : {ModernFeature::async_compute, ModernFeature::mesh_shaders,
                       ModernFeature::variable_rate_shading})
    CHECK(ge::gpu::modern_verdict(in, f).support == Support::not_here);
  in.native.async_compute = in.native.mesh_shaders = in.native.vrs_draw = true;
  for (const auto f : {ModernFeature::async_compute, ModernFeature::mesh_shaders,
                       ModernFeature::variable_rate_shading})
    CHECK(ge::gpu::modern_verdict(in, f).support == Support::not_used);
}

TEST(hdr_needs_a_gpu_and_on_vulkan_the_native_presenter) {
  CHECK(
      ge::gpu::modern_verdict(machine("vulkan"), ModernFeature::hdr).why.find("vid_sidepresent") !=
      std::string_view::npos);
  CHECK(ge::gpu::modern_verdict(machine("d3d12"), ModernFeature::hdr).support != Support::not_here);
  CHECK(ge::gpu::modern_verdict(machine("vulkan", true), ModernFeature::hdr).support ==
        Support::not_here);
  CHECK(ge::gpu::modern_verdict(machine("opengles"), ModernFeature::hdr).support ==
        Support::not_here);
  CHECK(ge::gpu::modern_verdict(machine("metal"), ModernFeature::hdr).support ==
        Support::at_window);
}

TEST(bindless_follows_the_resource_table) {
  CHECK(ge::gpu::modern_verdict(machine("vulkan"), ModernFeature::bindless).support ==
        Support::not_here);
  CHECK(ge::gpu::modern_verdict(machine("vulkan", false, true), ModernFeature::bindless).support !=
        Support::not_here);
}

TEST(what_dawn_lacks_names_the_native_side_path) {
  for (const auto& in : {machine("metal"), machine("vulkan"), machine("d3d12")}) {
    for (const auto f : {ModernFeature::async_compute, ModernFeature::vendor_sdks,
                         ModernFeature::mesh_shaders, ModernFeature::variable_rate_shading}) {
      CHECK(ge::gpu::modern_verdict(in, f).why.find("native side path") != std::string_view::npos);
    }
  }
}

TEST(the_upscaler_and_the_low_latency_mode_run_everywhere) {
  for (const auto& in : {machine("metal"), machine("vulkan", true), machine("d3d12")}) {
    CHECK(ge::gpu::modern_verdict(in, ModernFeature::upscale_fsr1).support == Support::yes);
    CHECK(ge::gpu::modern_verdict(in, ModernFeature::low_latency).support == Support::yes);
  }
}

TEST(the_device_reports_one_line_a_feature) {
  auto d = ge::test::test_device();
  if (!d) return;
  const auto lines = ge::gpu::modern_lines(ge::gpu::modern_inputs(*d));
  CHECK(static_cast<int>(lines.size()) == ge::gpu::kModernCount);
  CHECK(lines[0].rfind("hdr: ", 0) == 0);
}
