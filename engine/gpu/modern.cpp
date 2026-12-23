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

// A feature read off the native side path's probe: `where` with `why` when the GPU has it, not
// here when it lacks it or could not be asked. The sentences are literals: a verdict's why is a
// view.
ModernVerdict native_verdict(ModernVerdict v, const NativeCaps& native, bool has,
                             std::string_view lack, Support where, std::string_view why,
                             std::string_view no_path) {
  v.support = native.probed && has ? where : Support::not_here;
  v.why = !native.probed ? no_path : (has ? why : lack);
  return v;
}

}  // namespace

ModernInputs modern_inputs(const Device& device) {
  ModernInputs in;
  in.backend = device.report.backend;
  in.software = device.report.software;
  in.features = device.features;
  static const NativeCaps probed = probe_native(device.report.vendor_id, device.report.device_id);
  in.native = probed;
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
    case Support::not_used:
      return "not used";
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
        // Dawn's swap chains are sRGB on Vulkan; the native presenter's is scRGB.
        v.support = Support::at_window;
        v.why =
            "HDR output runs when vid_hdr and vid_sidepresent are on and the window offers HDR.";
      } else if (!native_backend(in.backend) || in.software) {
        v.support = Support::not_here;
        v.why = "HDR output needs a GPU on Metal, Direct3D 12 or Vulkan.";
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
      v.support = Support::yes;  // the temporal resolve's compute pass: every adapter
      break;
    case ModernFeature::upscale_metalfx:
      v.setting = "r_scale_smooth";
      v.row = "M105f";
      if (in.backend != "metal") {
        v.support = Support::not_here;
        v.why = "MetalFX runs only on Apple's GPUs.";
      } else {
        // The frame passes through the temporal scaler (render/metalfx.hpp) where it runs.
        v = native_verdict(v, in.native, in.native.upscaler == "metalfx",
                           "This GPU has no MetalFX temporal scaler.", Support::yes, "",
                           "MetalFX needs the native side path, which this build does not have.");
      }
      break;
    case ModernFeature::bindless:
      v.row = "M105g";
      if (!in.features.has(Feature::resource_table)) {
        v.support = Support::not_here;
        v.why = "This GPU's driver offers no resource table.";
      } else {
        v.support = Support::not_used;
        v.why = "Worlds draw from one streamed texture already, so a table has nothing to save.";
      }
      break;
    case ModernFeature::virtual_textures:
      v.setting = "r_virtual_textures";
      v.row = "M105h";
      v.support = Support::yes;  // a page table and an atlas in WGSL: every adapter
      break;
    case ModernFeature::frame_generation:
      v.setting = "vid_framegen";
      v.row = "M105i";
      // MetalFX's interpolator where a Mac has it, else the engine's own in compute
      // (render/frame_gen.hpp), which only a software adapter is too slow for.
      v.support = in.software ? Support::not_here : Support::yes;
      v.why = "Frame generation needs a GPU: this machine draws on its processor.";
      break;
    case ModernFeature::low_latency:
      v.setting = "vid_lowlatency";
      v.row = "M105c";
      v.support = Support::yes;  // the engine's own pacing (loop::in_force): every platform
      break;
    case ModernFeature::async_compute:
      v.row = "M105j";
      v = native_verdict(v, in.native, in.native.async_compute,
                         "This GPU has no compute queue apart from its graphics queue.",
                         Support::not_used,
                         "This GPU has a compute queue of its own; no compute pass is long enough "
                         "to gain from it.",
                         "Async compute needs the native side path, which cannot open here.");
      break;
    case ModernFeature::vendor_sdks:
      v.setting = "vid_lowlatency";
      v.row = "M105k";
      // On Direct3D 12 the driver paces Dawn's own frames; on Vulkan it paces the native
      // presenter's.
      v = native_verdict(v, in.native, !in.native.latency.empty(),
                         "This GPU's driver has neither Reflex nor Anti-Lag.",
                         in.backend == "vulkan" ? Support::at_window : Support::yes,
                         "Reflex or Anti-Lag runs when vid_lowlatency and vid_sidepresent are on.",
                         "Reflex and Anti-Lag need the native side path, which cannot open here.");
      break;
    case ModernFeature::mesh_shaders:
      v.row = "M105l";
      v = native_verdict(v, in.native, in.native.mesh_shaders, "This GPU has no mesh shaders.",
                         Support::not_used,
                         "This GPU has mesh shaders; the worlds are too small to gain from them.",
                         "Mesh shaders need the native side path, which cannot open here.");
      break;
    case ModernFeature::variable_rate_shading:
      v.row = "M105l";
      v = native_verdict(
          v, in.native, in.native.vrs_draw || in.native.vrs_image,
          "This GPU has no variable rate shading.", Support::not_used,
          "This GPU has variable rate shading; only a pass drawn by mesh shaders could use it.",
          "Variable rate shading needs the native side path, which cannot open here.");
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
