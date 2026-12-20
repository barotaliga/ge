// The native side path's look at the adapter through Vulkan: the loader opened at run time, an
// instance made and dropped, the adapter Dawn draws on found by its ids, its extensions, features
// and queue families read.
//
// ge:summary Vulkan probe beside Dawn: mesh shaders, shading rates, compute queues, sharing
// ge:keywords gpu native-side-path vulkan probe vk-ext-mesh-shader fragment-shading-rate
// ge:keywords compute-queue external-memory-fd external-semaphore dlopen vulkan-loader
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/native/d3d12_side.hpp"
#include "gpu/native/metal_side.hpp"
#include "gpu/native/native_caps.hpp"

#if defined(GE_GPU_NATIVE_VULKAN)
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#endif

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN)
namespace {

// The loader, opened once and kept for the process (closing it under a driver's threads is unsafe).
PFN_vkGetInstanceProcAddr open_loader() {
#if defined(_WIN32)
  HMODULE lib = LoadLibraryA("vulkan-1.dll");
  if (lib == nullptr) return nullptr;
  return reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      reinterpret_cast<void*>(GetProcAddress(lib, "vkGetInstanceProcAddr")));
#else
  void* lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
  if (lib == nullptr) lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
  if (lib == nullptr) return nullptr;
  return reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
#endif
}

bool has_extension(const std::vector<VkExtensionProperties>& list, const char* name) {
  for (const VkExtensionProperties& e : list)
    if (std::strcmp(e.extensionName, name) == 0) return true;
  return false;
}

#if defined(_WIN32)
constexpr const char* kMemoryExt = "VK_KHR_external_memory_win32";
constexpr const char* kSemaphoreExt = "VK_KHR_external_semaphore_win32";
#else
constexpr const char* kMemoryExt = "VK_KHR_external_memory_fd";
constexpr const char* kSemaphoreExt = "VK_KHR_external_semaphore_fd";
#endif

}  // namespace

void* vulkan_loader() {
  static const PFN_vkGetInstanceProcAddr gipa = open_loader();
  return reinterpret_cast<void*>(gipa);
}

NativeCaps probe_vulkan(uint32_t vendor_id, uint32_t device_id) {
  NativeCaps caps;
  caps.api = "vulkan";
  const auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(vulkan_loader());
  if (gipa == nullptr) {
    caps.why = "No Vulkan driver is installed.";
    return caps;
  }
  const auto create_instance =
      reinterpret_cast<PFN_vkCreateInstance>(gipa(nullptr, "vkCreateInstance"));
  if (create_instance == nullptr) {
    caps.why = "The Vulkan loader is incomplete.";
    return caps;
  }
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.pApplicationName = "ge.native";
  app.apiVersion = VK_API_VERSION_1_1;
  VkInstanceCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  info.pApplicationInfo = &app;
  VkInstance instance = VK_NULL_HANDLE;
  if (create_instance(&info, nullptr, &instance) != VK_SUCCESS) {
    caps.why = "The Vulkan driver refused a 1.1 instance.";
    return caps;
  }
#define GE_VK(name) const auto name = reinterpret_cast<PFN_##name>(gipa(instance, #name))
  GE_VK(vkDestroyInstance);
  GE_VK(vkEnumeratePhysicalDevices);
  GE_VK(vkGetPhysicalDeviceProperties);
  GE_VK(vkEnumerateDeviceExtensionProperties);
  GE_VK(vkGetPhysicalDeviceFeatures2);
  GE_VK(vkGetPhysicalDeviceQueueFamilyProperties);
#undef GE_VK
  uint32_t count = 0;
  vkEnumeratePhysicalDevices(instance, &count, nullptr);
  std::vector<VkPhysicalDevice> gpus(count);
  vkEnumeratePhysicalDevices(instance, &count, gpus.data());
  VkPhysicalDevice gpu = VK_NULL_HANDLE;
  VkPhysicalDeviceProperties props{};
  for (VkPhysicalDevice g : gpus) {
    vkGetPhysicalDeviceProperties(g, &props);
    if ((vendor_id == 0 && device_id == 0) ||
        (props.vendorID == vendor_id && props.deviceID == device_id)) {
      gpu = g;
      break;
    }
  }
  if (gpu == VK_NULL_HANDLE) {
    vkDestroyInstance(instance, nullptr);
    caps.why = "Vulkan does not list the GPU the game draws on.";
    return caps;
  }
  caps.probed = true;
  caps.device = props.deviceName;

  uint32_t n = 0;
  vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> exts(n);
  vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, exts.data());

  VkPhysicalDeviceMeshShaderFeaturesEXT mesh{};
  mesh.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
  VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate{};
  rate.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
  VkPhysicalDeviceFeatures2 features{};
  features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  void** tail = &features.pNext;
  const bool has_mesh = has_extension(exts, VK_EXT_MESH_SHADER_EXTENSION_NAME);
  const bool has_rate = has_extension(exts, VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
  if (has_mesh) {
    *tail = &mesh;
    tail = &mesh.pNext;
  }
  if (has_rate) *tail = &rate;  // the chain's last link
  if (vkGetPhysicalDeviceFeatures2 != nullptr) vkGetPhysicalDeviceFeatures2(gpu, &features);
  caps.mesh_shaders = has_mesh && mesh.meshShader == VK_TRUE && mesh.taskShader == VK_TRUE;
  caps.vrs_draw = has_rate && rate.pipelineFragmentShadingRate == VK_TRUE;
  caps.vrs_primitive = has_rate && rate.primitiveFragmentShadingRate == VK_TRUE;
  caps.vrs_image = has_rate && rate.attachmentFragmentShadingRate == VK_TRUE;
  caps.share_memory = has_extension(exts, kMemoryExt);
  caps.share_semaphores = has_extension(exts, kSemaphoreExt);
  // The vendors' latency marks, named literally: older headers lack the second's macro.
  if (has_extension(exts, "VK_NV_low_latency2"))
    caps.latency = "reflex";
  else if (has_extension(exts, "VK_AMD_anti_lag"))
    caps.latency = "anti-lag";

  uint32_t families = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(gpu, &families, nullptr);
  std::vector<VkQueueFamilyProperties> queues(families);
  vkGetPhysicalDeviceQueueFamilyProperties(gpu, &families, queues.data());
  for (const VkQueueFamilyProperties& q : queues)
    if ((q.queueFlags & VK_QUEUE_COMPUTE_BIT) && !(q.queueFlags & VK_QUEUE_GRAPHICS_BIT))
      caps.async_compute = true;
  vkDestroyInstance(instance, nullptr);
  return caps;
}

NativeCaps probe_native(uint32_t vendor_id, uint32_t device_id) {
#if defined(GE_GPU_NATIVE_D3D12)
  return probe_d3d12(vendor_id, device_id);  // Windows' side path is Direct3D 12 (d3d12_side.hpp)
#else
  return probe_vulkan(vendor_id, device_id);
#endif
}

#else

void* vulkan_loader() { return nullptr; }

NativeCaps probe_vulkan(uint32_t, uint32_t) {
  NativeCaps caps;
  caps.api = "vulkan";
  caps.why = "This build has no Vulkan side path (built without the Vulkan headers).";
  return caps;
}

NativeCaps probe_native([[maybe_unused]] uint32_t vendor_id, [[maybe_unused]] uint32_t device_id) {
#if defined(GE_GPU_NATIVE_D3D12)
  NativeCaps caps = probe_d3d12(vendor_id, device_id);  // Windows' side path (d3d12_side.hpp)
#elif defined(__APPLE__)
  NativeCaps caps = probe_metal();  // the Mac's side path is Metal (metal_side.hpp)
  caps.api = "metal";
#else
  NativeCaps caps;
  caps.api = "vulkan";
  caps.why = "This build has no native side path (built without the Vulkan headers).";
#endif
  return caps;
}

#endif

std::string native_line(const NativeCaps& caps) {
  if (!caps.probed) return caps.api + ": " + caps.why;
  std::string s = caps.api + " on " + caps.device + ":";
  const auto add = [&](bool on, std::string_view name) {
    s += ' ';
    if (!on) s += "no-";
    s += name;
  };
  add(caps.mesh_shaders, "mesh-shaders");
  add(caps.vrs_draw, "vrs-draw");
  add(caps.vrs_primitive, "vrs-primitive");
  add(caps.vrs_image, "vrs-image");
  add(caps.async_compute, "async-compute");
  add(caps.share_memory, "share-memory");
  add(caps.share_semaphores, "share-semaphores");
  if (!caps.latency.empty()) s += " latency-marks=" + caps.latency;
  if (!caps.upscaler.empty()) s += " upscaler=" + caps.upscaler;
  if (!caps.frame_gen.empty()) s += " frame-gen=" + caps.frame_gen;
  if (!caps.frame_gen_why.empty()) s += " (no frame-gen: " + caps.frame_gen_why + ")";
  if (!caps.vendor_upscalers.empty()) s += " vendor-upscalers=" + caps.vendor_upscalers;
  return s;
}

}  // namespace ge::gpu
