// THE VENDORS' UPSCALERS AS PLUG-INS (M105k): NVIDIA's DLSS (and later Intel's XeSS) run on the
// native side device, but their SDKs are closed object code, so they never enter `ge_gpu`. Each
// lives in the library `ge_vendor_upscale` (engine/gpu/vendor/, built only when the builder
// fetches the SDK: cmake/VendorUpscalers.cmake), which only an MPL program links, and registers
// itself here from a static initializer. The Vulkan side device asks every registered upscaler
// for the extensions it needs before it makes its instance and device, then opens each on the
// device it made: the ones that run are named in `NativeCaps::vendor_upscalers`, the others'
// reasons in `NativeCaps::vendor_why`. A program that links none sees an empty list.
//
// The Vulkan handles cross as `void*` so this header needs no Vulkan headers.
//
// ge:summary The vendors' closed upscalers (DLSS) as plug-ins the Vulkan side device opens
// ge:keywords gpu native-side-path dlss xess vendor-upscaler plug-in register closed-sdk
// ge:keywords vendor_upscalers register_vendor_upscaler mpl-only
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

namespace ge::gpu {

struct VendorUpscalerVk {
  const char* name;  // "dlss"
  // The instance and device extensions it asks for; the side device enables those the driver has
  // (one it lacks only makes `open` refuse).
  void (*extensions)(std::vector<std::string>& instance, std::vector<std::string>& device);
  // Opened on the side device: true when it runs on this GPU, else false with `why` in a player's
  // words. `gipa` and `gdpa` are vkGetInstanceProcAddr and vkGetDeviceProcAddr.
  bool (*open)(void* instance, void* physical_device, void* device, void* gipa, void* gdpa,
               std::string& why);
  // Closed before the side device is destroyed (only after an `open` that answered true).
  void (*close)(void* device);
};

// Called by each upscaler's static initializer; `u` lives for the process.
void register_vendor_upscaler(const VendorUpscalerVk* u);
// Every upscaler registered, in the order they registered.
std::span<const VendorUpscalerVk* const> vendor_upscalers();

}  // namespace ge::gpu
