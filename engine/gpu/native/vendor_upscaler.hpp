// THE VENDORS' UPSCALERS AS PLUG-INS (M105k): NVIDIA's DLSS and Intel's XeSS run on the native
// side device, but their SDKs are closed object code, so they never enter `ge_gpu`. Each lives in
// the library `ge_vendor_upscale` (engine/gpu/vendor/, built only when the builder fetches the
// SDK: cmake/VendorUpscalers.cmake), which only an MPL program links, and registers itself here
// from a static initializer, for the side device of its platform: Vulkan (DLSS on Linux) or
// Direct3D 12 (DLSS and XeSS on Windows). The Vulkan side device asks every registered upscaler
// for the extensions it needs before it makes its instance and device; each side device then
// opens every upscaler of its API on the device it made: the ones that run are named in
// `NativeCaps::vendor_upscalers`, the others' reasons in `NativeCaps::vendor_why`. A program that
// links none sees an empty list.
//
// The Vulkan and Direct3D 12 handles cross as `void*` so this header needs neither API's headers.
//
// ge:summary The vendors' closed upscalers (DLSS, XeSS) as plug-ins the side devices open
// ge:keywords gpu native-side-path dlss xess vendor-upscaler plug-in register closed-sdk
// ge:keywords vendor_upscalers register_vendor_upscaler mpl-only vendor_upscalers_d3d12
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ge::gpu {

// An image the side device made, as a vendor's SDK takes it: VkImage, a view of the whole image,
// its VkFormat and size. In VK_IMAGE_LAYOUT_GENERAL while the vendor records.
struct VendorImageVk {
  void* image = nullptr;
  void* view = nullptr;
  uint32_t format = 0;
  uint32_t width = 0, height = 0;
};

// One frame to upscale (VulkanSide::upscale's SideUpscale, its images resolved).
struct VendorFrameVk {
  VendorImageVk colour, depth, motion, output;
  float jitter[2] = {0, 0};
  float motion_scale[2] = {1, 1};
  bool reset = false;
  bool hdr = false;             // the colour is linear HDR (RGBA16F), not 8-bit sRGB
  bool depth_inverted = false;  // reversed-z: 1 is the near plane
};

struct VendorUpscalerVk {
  const char* name;  // "dlss"
  // The instance and device extensions it asks for; the side device enables those the driver has
  // (one it lacks only makes `open` refuse).
  void (*extensions)(std::vector<std::string>& instance, std::vector<std::string>& device);
  // Opened on the side device: true when it runs on this GPU, else false with `why` in a player's
  // words. `gipa` and `gdpa` are vkGetInstanceProcAddr and vkGetDeviceProcAddr.
  bool (*open)(void* instance, void* physical_device, void* device, void* gipa, void* gdpa,
               std::string& why);
  // Records the upscale of `frame` into `command_buffer` (the side device submits and waits): true,
  // else false with `why` in a player's words.
  bool (*evaluate)(void* device, void* command_buffer, const VendorFrameVk& frame,
                   std::string& why);
  // Closed before the side device is destroyed (only after an `open` that answered true).
  void (*close)(void* device);
};

// Called by each upscaler's static initializer; `u` lives for the process.
void register_vendor_upscaler(const VendorUpscalerVk* u);
// Every upscaler registered, in the order they registered.
std::span<const VendorUpscalerVk* const> vendor_upscalers();

// DIRECT3D 12 (Windows): a resource the side device made (ID3D12Resource*), its DXGI_FORMAT and
// size. The colour, depth and motion are in the NON_PIXEL_SHADER_RESOURCE state while the vendor
// records, the output in UNORDERED_ACCESS.
struct VendorImageD3D12 {
  void* resource = nullptr;
  uint32_t format = 0;
  uint32_t width = 0, height = 0;
};

struct VendorFrameD3D12 {
  VendorImageD3D12 colour, depth, motion, output;
  float jitter[2] = {0, 0};
  float motion_scale[2] = {1, 1};
  bool reset = false;
  bool hdr = false;             // the colour is linear HDR (RGBA16F), not 8-bit sRGB
  bool depth_inverted = false;  // reversed-z: 1 is the near plane
};

struct VendorUpscalerD3D12 {
  const char* name;  // "dlss", "xess"
  // Opened on the side device (ID3D12Device*): true when it runs on this GPU, else false with
  // `why` in a player's words.
  bool (*open)(void* device, std::string& why);
  // Records the upscale of `frame` into `command_list` (ID3D12GraphicsCommandList*; the side
  // device submits and waits): true, else false with `why` in a player's words.
  bool (*evaluate)(void* device, void* command_list, const VendorFrameD3D12& frame,
                   std::string& why);
  // Closed before the side device is released (only after an `open` that answered true).
  void (*close)(void* device);
};

void register_vendor_upscaler_d3d12(const VendorUpscalerD3D12* u);
std::span<const VendorUpscalerD3D12* const> vendor_upscalers_d3d12();

}  // namespace ge::gpu
