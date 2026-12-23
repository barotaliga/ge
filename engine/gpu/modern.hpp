// THE MODERN FEATURES' VERDICTS (docs/goals/M105.md, docs/rendering.md § The backend): for each
// modern GPU feature (HDR output, the upscalers, frame generation, the low-latency mode, bindless
// and virtual textures, async compute, the vendors' SDKs, mesh shaders, variable rate shading)
// whether this device can run it, and if not, why, in one place. A feature's code asks
// `modern_verdict` and turns itself off on anything but `Support::yes`; the window prints every
// verdict once at start, and `gpu_features` prints them on demand, so a player or an agent reads
// why a setting does nothing on their machine.
//
// The verdict is a pure function of what the device reports (`ModernInputs`: the backend, the
// software adapter, the feature tiers), so a test covers every machine without its GPU. What a
// verdict cannot know before the window exists (whether the display has HDR headroom) the feature
// decides at the window, and its verdict here says so.
//
// ge:summary Modern GPU features' verdicts: which run on this device, which do not, and why
// ge:keywords gpu modern-features hdr edr upscale fsr metalfx frame-generation low-latency
// ge:keywords reflex anti-lag dlss bindless resource-table virtual-textures async-compute
// ge:keywords mesh-shaders variable-rate-shading vrs feature-detection gpu_features
// ge:keywords native-side-path
// ge:skill gpu
// ge:test tests/gpu_modern_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/native_caps.hpp"

namespace ge::gpu {

enum class ModernFeature : uint8_t {
  hdr,                    // HDR and EDR output (M105b)
  upscale_fsr1,           // spatial upscaling in WGSL (M105d)
  upscale_fsr,            // temporal upscaling in WGSL (M105e)
  upscale_metalfx,        // Apple's scalers over shared textures (M105f)
  bindless,               // Dawn's sampling resource table (M105g)
  virtual_textures,       // a page table and a physical atlas in WGSL (M105h)
  frame_generation,       // frames made between drawn frames, by MetalFX or in compute (M105i)
  low_latency,            // the engine's own pacing at its tightest (M105c)
  async_compute,          // a second queue, on the native side path (M105j)
  vendor_sdks,            // Reflex, Anti-Lag 2, DLSS, XeSS, on the native side path (M105k)
  mesh_shaders,           // on the native side path (M105l)
  variable_rate_shading,  // on the native side path (M105l)
  count,
};
inline constexpr int kModernCount = static_cast<int>(ModernFeature::count);

enum class Support : uint8_t {
  yes,        // runs here: its setting decides
  at_window,  // the device can; the window or its display decides as it opens (HDR's headroom)
  not_used,   // the device can, and the engine's side is built, but no pass draws faster for it
  not_here,   // this device or platform lacks what it needs
};

struct ModernVerdict {
  Support support = Support::not_here;
  std::string_view why;  // a sentence a player can read; empty when it runs
  // The setting that turns it on ("vid_hdr"; the upscalers' is Shooter's Edge's r_scale_smooth,
  // whose values pick one); empty when none.
  std::string_view setting;
  std::string_view row;  // its roadmap row ("M105b")
};

// What a verdict reads off a device; `modern_inputs(device)` fills it.
struct ModernInputs {
  std::string_view backend;  // "metal", "vulkan", "d3d12", "opengl", ...
  bool software = false;     // a CPU adapter (lavapipe, SwiftShader)
  Features features;
  NativeCaps native;  // the native side path's look at the same GPU (not probed: unknown)
};

// The device's inputs, the native side path's probe taken once a process (gpu/native).
ModernInputs modern_inputs(const Device& device);
ModernVerdict modern_verdict(const ModernInputs& in, ModernFeature f);
inline ModernVerdict modern_verdict(const Device& device, ModernFeature f) {
  return modern_verdict(modern_inputs(device), f);
}

// The feature's name as a line spells it ("hdr", "upscale-fsr1").
std::string_view modern_name(ModernFeature f);
// The verdict's word ("yes", "at the window", "not used", "not here").
std::string_view support_word(Support s);
// One line per feature: "hdr: at the window (vid_hdr, M105b): ...".
std::vector<std::string> modern_lines(const ModernInputs& in);

}  // namespace ge::gpu
