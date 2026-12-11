// The modern features' verdicts, feature by feature: what each needs of the device, and the
// reason it gives when the device lacks it. A row that lands moves its feature's verdict here.
//
// ge:summary The verdict of each modern GPU feature from the backend, adapter and tiers
// ge:keywords gpu modern-features verdict support waits-on-dawn not-built
// ge:skill gpu
// ge:test tests/gpu_modern_test.cpp
#include "gpu/modern.hpp"

namespace ge::gpu {

namespace {

bool native_backend(std::string_view b) { return b == "metal" || b == "d3d12"; }

}  // namespace

ModernInputs modern_inputs(const Device& device) {
  ModernInputs in;
  in.backend = device.report.backend;
  in.software = device.report.software;
  in.features = device.features;
  return in;
}

std::string_view modern_name(ModernFeature f) {
  static constexpr std::array<std::string_view, kModernCount> kNames = {
      "hdr",           "upscale-fsr1",     "upscale-fsr",      "upscale-metalfx",
      "bindless",      "virtual-textures", "frame-generation", "low-latency",
      "async-compute", "vendor-sdks",      "mesh-shaders",     "variable-rate-shading",
  };
  const int i = static_cast<int>(f);
  return i >= 0 && i < kModernCount ? kNames[i] : "unknown";
}

std::string_view support_word(Support s) {
  switch (s) {
    case Support::yes:
      return "yes";
    case Support::at_window:
      return "at the window";
    case Support::not_built:
      return "not built";
    case Support::not_here:
      return "not here";
  }
  return "unknown";
}

ModernVerdict modern_verdict(const ModernInputs& in, ModernFeature f) {
  ModernVerdict v;
  switch (f) {
    case ModernFeature::hdr:
      v.setting = "vid_hdr";
      v.row = "M105b";
      if (in.backend == "vulkan" && !in.software) {
        v.support = Support::not_built;
        v.why = "HDR output on Vulkan needs the native presenter, which is not built yet.";
      } else if (!native_backend(in.backend) || in.software) {
        v.support = Support::not_here;
        v.why = "HDR output needs a GPU on Metal or Direct3D 12.";
      } else {
        v.support = Support::at_window;
        v.why = "HDR output runs when vid_hdr is on and the window's display shows HDR.";
      }
      break;
    case ModernFeature::upscale_fsr1:
      v.setting = "r_scale_smooth";
      v.row = "M105d";
      v.support = Support::yes;  // a compute pass: every adapter, the software one included
      break;
    case ModernFeature::upscale_fsr:
      v.setting = "r_scale_smooth";
      v.row = "M105e";
      v.support = Support::not_built;
      v.why = "The temporal upscaler is not built yet.";
      break;
    case ModernFeature::upscale_metalfx:
      v.setting = "r_scale_smooth";
      v.row = "M105f";
      if (in.backend != "metal") {
        v.support = Support::not_here;
        v.why = "MetalFX runs only on Apple's GPUs.";
      } else {
        v.support = Support::not_built;
        v.why = "MetalFX is not built yet.";
      }
      break;
    case ModernFeature::bindless:
      v.setting = "r_bindless";
      v.row = "M105g";
      if (!in.features.has(Feature::resource_table)) {
        v.support = Support::not_here;
        v.why = "This GPU's driver offers no resource table.";
      } else {
        v.support = Support::not_built;
        v.why = "Bindless materials are not built yet.";
      }
      break;
    case ModernFeature::virtual_textures:
      v.row = "M105h";
      v.support = Support::not_built;
      v.why = "Virtual textures are not built yet.";
      break;
    case ModernFeature::frame_generation:
      v.row = "M105i";
      if (in.backend != "metal") {
        v.support = Support::not_built;
        v.why = "Frame generation needs the native presenter, which is not built yet.";
      } else {
        v.support = Support::not_built;
        v.why = "Frame generation is not built yet.";
      }
      break;
    case ModernFeature::low_latency:
      v.setting = "vid_lowlatency";
      v.row = "M105c";
      v.support = Support::yes;  // the engine's own pacing (loop::in_force): every platform
      break;
    case ModernFeature::async_compute:
      v.row = "M105j";
      v.support = Support::not_built;
      v.why = "Async compute needs the native side path, which is not built yet.";
      break;
    case ModernFeature::vendor_sdks:
      v.row = "M105k";
      v.support = Support::not_built;
      v.why = "Reflex, Anti-Lag and DLSS need the native side path, which is not built yet.";
      break;
    case ModernFeature::mesh_shaders:
      v.row = "M105l";
      v.support = Support::not_built;
      v.why = "Mesh shaders need the native side path, which is not built yet.";
      break;
    case ModernFeature::variable_rate_shading:
      v.row = "M105l";
      v.support = Support::not_built;
      v.why = "Variable rate shading needs the native side path, which is not built yet.";
      break;
    case ModernFeature::count:
      break;
  }
  if (v.support == Support::yes) v.why = {};
  return v;
}

std::vector<std::string> modern_lines(const ModernInputs& in) {
  std::vector<std::string> lines;
  for (int i = 0; i < kModernCount; ++i) {
    const auto f = static_cast<ModernFeature>(i);
    const ModernVerdict v = modern_verdict(in, f);
    std::string line = std::string(modern_name(f)) + ": " + std::string(support_word(v.support));
    std::string tag;
    if (!v.setting.empty()) tag = std::string(v.setting);
    if (!v.row.empty()) tag += (tag.empty() ? "" : ", ") + std::string(v.row);
    if (!tag.empty()) line += " (" + tag + ")";
    if (!v.why.empty()) line += ": " + std::string(v.why);
    lines.push_back(std::move(line));
  }
  return lines;
}

}  // namespace ge::gpu
