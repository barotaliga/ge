// THE NATIVE SIDE PATH'S FIRST LOOK (M105m; docs/rendering.md § What Dawn does not reach): what
// the GPU under Dawn offers through its own API that Dawn does not expose, read once at start by
// a native device opened beside Dawn's on the same adapter (Vulkan today: its loader opened at
// run time, so a machine without one runs as before). The modern features' verdicts read it
// (`gpu/modern.hpp`): a feature the hardware lacks is "not here" with the reason, one it has waits
// only on its pass.
//
// What it answers: mesh and task shaders, variable rate shading (per draw, per primitive, from an
// image), a compute queue apart from the graphics one (async compute), the platform's own
// upscalers (MetalFX), and the external memory
// and semaphores a texture and a fence are shared with Dawn through. The adapter is matched by
// vendor and device id, so the answer is about the GPU Dawn draws on.
//
// ge:summary Native GPU capabilities beside Dawn: mesh shaders, VRS, async compute, sharing
// ge:keywords gpu native-side-path vulkan mesh-shaders variable-rate-shading vrs async-compute
// ge:keywords external-memory shared-semaphore compute-queue native_caps probe_native metalfx
// ge:keywords frame-generation frame_gen
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#pragma once

#include <cstdint>
#include <string>

namespace ge::gpu {

// The reasons frame generation is missing on a Mac (NativeCaps::frame_gen_why), kept as constants
// so a verdict can point at them for as long as the program runs.
inline constexpr const char* kFrameGenTooOld =
    "This Mac has no MetalFX frame interpolator (it needs macOS 26).";
inline constexpr const char* kFrameGenRefused =
    "MetalFX says this GPU has no frame interpolator, and refused a trial one.";

struct NativeCaps {
  bool probed = false;  // a native device was opened on the adapter (false: nothing below is known)
  std::string api;      // "vulkan", "metal", "d3d12"
  std::string why;      // when not probed: why, in a player's words
  std::string device;   // the native API's name for the GPU
  bool mesh_shaders = false;      // task and mesh shaders (VK_EXT_mesh_shader)
  bool vrs_draw = false;          // a shading rate per draw (pipeline)
  bool vrs_primitive = false;     // per primitive
  bool vrs_image = false;         // from a rate image over the screen
  bool async_compute = false;     // a queue family with compute and without graphics
  bool share_memory = false;      // textures shared with Dawn (external memory by fd or handle)
  bool share_semaphores = false;  // fences shared with Dawn (external semaphores)
  // The vendor's frame-latency marks the driver takes ("reflex": NVIDIA's VK_NV_low_latency2 or
  // Reflex on D3D12; "anti-lag": AMD's VK_AMD_anti_lag or Anti-Lag 2 on D3D12); empty: none. Both
  // mark the frame where it is presented, so they run on the native presenter (M105k).
  std::string latency;
  // The platform's own upscalers ("metalfx": MetalFX's spatial and temporal scalers;
  // "metalfx-spatial": the spatial one alone); empty: none (M105f).
  std::string upscaler;
  // The platform's own frame generation ("metalfx": MetalFX's frame interpolator, macOS 26 and
  // iOS 26 on Apple silicon); empty: none (M105i).
  std::string frame_gen;
  // Where it is empty on a machine that should have it, why: the class missing, the device
  // refused, or a trial interpolator refused (the Mac's report names the step).
  std::string frame_gen_why;  // kFrameGenTooOld or kFrameGenRefused
  // The vendors' upscalers opened on the side device, Vulkan's or Direct3D 12's
  // (gpu/native/vendor_upscaler.hpp: "dlss", "xess"; space-separated; empty: none ran), and why
  // each other one linked did not ("dlss: <reason>"; "; " between).
  std::string vendor_upscalers;
  std::string vendor_why;
};

// Open the native API beside Dawn and read the adapter that has `vendor_id` and `device_id` (Dawn's
// AdapterInfo); 0, 0 takes the first. Never throws; on any machine without the API `probed` is
// false and `why` says so.
NativeCaps probe_native(uint32_t vendor_id, uint32_t device_id);

// The same look through Vulkan alone (what `probe_native` answers off Windows and Apple; the Vulkan
// side device's own caps on every platform).
NativeCaps probe_vulkan(uint32_t vendor_id, uint32_t device_id);

// The Vulkan loader's vkGetInstanceProcAddr, opened once for the process and kept (closing it
// under a driver's threads is unsafe); nullptr where there is none or the build has no side path.
void* vulkan_loader();

// One line for a log or the gpu-modern lab: "vulkan on <device>: mesh-shaders vrs-draw ...", with
// " latency-marks=<kind>" at the end where the driver takes them.
std::string native_line(const NativeCaps& caps);

// THE SIDE DEVICES' SHARED WORDS (Vulkan's and Direct3D 12's).

// What an image is made for: drawn (and sampled by Dawn, also as sRGB), written by side
// dispatches (storage usage; its views stay RGBA8, since no GPU stores to sRGB), or an HDR frame
// (RGBA16F, linear: Dawn draws it, the presenter shows it; read back as raw half floats), or a
// pass's depth written out (R32F, 0 near to 1 far; Dawn samples it as R32Float; read back as raw
// floats), or a frame's motion (RG16F: where each pixel was last frame, in pixels, Dawn draws it).
// An HDR image also takes storage writes: a vendor's upscaler writes its output into one.
enum class SideImageUse : uint8_t { draw, compute, hdr, depth, motion };

// One frame for a vendor's upscaler (`VulkanSide::upscale`, `D3D12Side::upscale`): the frame drawn
// small and jittered, its depth and its motion, all the render size, and the output it writes at
// the shown size.
struct SideUpscale {
  uint32_t colour = 0;       // SideImageUse::hdr (linear) or draw (sRGB-encoded 8-bit)
  uint32_t depth = 0;        // SideImageUse::depth, 0 near to 1 far (or 1 near, `depth_inverted`)
  uint32_t motion = 0;       // SideImageUse::motion, render pixels from this frame to the last
  uint32_t output = 0;       // SideImageUse::hdr or compute, the shown size
  float jitter[2] = {0, 0};  // the projection's offset this frame, in render pixels
  float motion_scale[2] = {1, 1};  // what turns `motion`'s values into render pixels
  bool reset = false;              // the history means nothing (a cut, a new map)
  bool depth_inverted = false;     // reversed-z: 1 is the near plane
};

}  // namespace ge::gpu
