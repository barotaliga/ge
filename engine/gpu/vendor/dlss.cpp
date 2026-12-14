// NVIDIA'S DLSS ON THE VULKAN SIDE DEVICE (M105k): NVIDIA's NGX opened on the side device's own
// instance and device, and asked whether its super resolution runs on this GPU and driver. Built
// only into `ge_vendor_upscale` when the builder fetched the SDK (`-DGE_DLSS=ON`,
// cmake/VendorUpscalers.cmake), linked only into MPL programs. Registers itself with the side
// device from a static initializer (gpu/native/vendor_upscaler.hpp).
//
// NGX finds DLSS's run-time library (copied beside the program by the build) in the program's own
// folder, and writes its logs under the temporary folder's `ge-ngx`.
//
// ge:summary NVIDIA's DLSS opened on the Vulkan side device (NGX), its availability read
// ge:keywords gpu dlss ngx nvidia vendor-upscaler super-resolution native-side-path vulkan
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "gpu/native/vendor_upscaler.hpp"

#if defined(__linux__)
#include <unistd.h>
#endif

#include <vulkan/vulkan_core.h>

#include <nvsdk_ngx_helpers_vk.h>
#include <nvsdk_ngx_vk.h>

namespace ge::gpu {

namespace {

// This engine's project id for NGX's custom-engine route (a fixed GUID, not a game's).
constexpr const char* kProjectId = "b53befbe-d2f8-4bdd-85ec-55d6e28989e1";

std::filesystem::path program_folder() {
#if defined(__linux__)
  std::error_code ec;
  const std::filesystem::path exe = std::filesystem::read_symlink("/proc/self/exe", ec);
  if (!ec) return exe.parent_path();
#endif
  return std::filesystem::current_path();
}

std::string result_words(NVSDK_NGX_Result r) {
  switch (r) {
    case NVSDK_NGX_Result_FAIL_FeatureNotSupported:
      return "this GPU has no DLSS";
    case NVSDK_NGX_Result_FAIL_PlatformError:
      return "the driver is not NVIDIA's, or is too old for DLSS";
    case NVSDK_NGX_Result_FAIL_OutOfDate:
      return "the NVIDIA driver is too old for DLSS: update it";
    case NVSDK_NGX_Result_FAIL_UnableToWriteToAppDataPath:
      return "DLSS could not write its log folder";
    default:
      return "DLSS did not start (NGX " + std::to_string(static_cast<unsigned>(r)) + ")";
  }
}

void extensions(std::vector<std::string>& instance, std::vector<std::string>& device) {
  unsigned int ni = 0, nd = 0;
  const char** inst = nullptr;
  const char** dev = nullptr;
  if (NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_RequiredExtensions(&ni, &inst, &nd, &dev))) return;
  for (unsigned int i = 0; i < ni; i++) instance.emplace_back(inst[i]);
  for (unsigned int i = 0; i < nd; i++) device.emplace_back(dev[i]);
}

bool open(void* instance, void* physical_device, void* device, void* gipa, void* gdpa,
          std::string& why) {
  const std::filesystem::path logs = std::filesystem::temp_directory_path() / "ge-ngx";
  std::error_code ec;
  std::filesystem::create_directories(logs, ec);
  const std::wstring logs_w = logs.wstring();
  const std::wstring folder = program_folder().wstring();
  const wchar_t* paths[] = {folder.c_str()};
  NVSDK_NGX_FeatureCommonInfo info{};
  info.PathListInfo.Path = paths;
  info.PathListInfo.Length = 1;
  const auto vk_device = static_cast<VkDevice>(device);
  const NVSDK_NGX_Result r = NVSDK_NGX_VULKAN_Init_with_ProjectID(
      kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, "1", logs_w.c_str(),
      static_cast<VkInstance>(instance), static_cast<VkPhysicalDevice>(physical_device), vk_device,
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(gipa),
      reinterpret_cast<PFN_vkGetDeviceProcAddr>(gdpa), &info);
  if (NVSDK_NGX_FAILED(r)) {
    why = result_words(r);
    return false;
  }
  NVSDK_NGX_Parameter* caps = nullptr;
  int available = 0, needs_driver = 0;
  if (NVSDK_NGX_SUCCEED(NVSDK_NGX_VULKAN_GetCapabilityParameters(&caps)) && caps != nullptr) {
    NVSDK_NGX_Parameter_GetI(caps, NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    NVSDK_NGX_Parameter_GetI(caps, NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver,
                             &needs_driver);
    NVSDK_NGX_VULKAN_DestroyParameters(caps);
  }
  if (available == 0) {
    why = needs_driver != 0 ? "the NVIDIA driver is too old for DLSS: update it"
                            : "this GPU has no DLSS";
    NVSDK_NGX_VULKAN_Shutdown1(vk_device);
    return false;
  }
  return true;
}

void close(void* device) { NVSDK_NGX_VULKAN_Shutdown1(static_cast<VkDevice>(device)); }

constexpr VendorUpscalerVk kDlss{"dlss", extensions, open, close};

// Registered when the program starts (the program links this library whole).
[[maybe_unused]] const bool kRegistered = [] {
  register_vendor_upscaler(&kDlss);
  return true;
}();

}  // namespace

}  // namespace ge::gpu
