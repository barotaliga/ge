// NVIDIA'S DLSS ON THE VULKAN SIDE DEVICE (M105k): NVIDIA's NGX opened on the side device's own
// instance and device, and asked whether its super resolution runs on this GPU and driver. Built
// only into `ge_vendor_upscale` when the builder fetched the SDK (`-DGE_DLSS=ON`,
// cmake/VendorUpscalers.cmake), linked only into MPL programs. Registers itself with the side
// device from a static initializer (gpu/native/vendor_upscaler.hpp).
//
// Each frame (`evaluate`) is recorded into the side device's command buffer. The feature (DLSS's
// history and network) is made in that same command buffer at the first frame and made again when
// the render size, the shown size or the colour's kind (HDR or 8-bit) changes; it is released when
// the device closes.
//
// NGX finds DLSS's run-time library (copied beside the program by the build) in the program's own
// folder, and writes its logs under the temporary folder's `ge-ngx`.
//
// ge:summary NVIDIA's DLSS on the Vulkan side device (NGX): opened, its feature made, upscaling
// ge:keywords gpu dlss ngx nvidia vendor-upscaler super-resolution native-side-path vulkan
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#include <cstdint>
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

// The one feature in use: the side device opens DLSS once per process.
struct Feature {
  NVSDK_NGX_Handle* handle = nullptr;
  NVSDK_NGX_Parameter* params = nullptr;
  uint32_t width = 0, height = 0, out_width = 0, out_height = 0;
  bool hdr = false;
  bool depth_inverted = false;
};
Feature g_feature;

void release(Feature& f) {
  if (f.handle != nullptr) NVSDK_NGX_VULKAN_ReleaseFeature(f.handle);
  f.handle = nullptr;
}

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
  if (available == 0 || NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_AllocateParameters(&g_feature.params))) {
    why = needs_driver != 0 ? "the NVIDIA driver is too old for DLSS: update it"
                            : "this GPU has no DLSS";
    NVSDK_NGX_VULKAN_Shutdown1(vk_device);
    return false;
  }
  return true;
}

NVSDK_NGX_Resource_VK resource(const VendorImageVk& im, bool write) {
  return NVSDK_NGX_Create_ImageView_Resource_VK(
      static_cast<VkImageView>(im.view), static_cast<VkImage>(im.image),
      VkImageSubresourceRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
      static_cast<VkFormat>(im.format), im.width, im.height, write);
}

bool evaluate(void* device, void* command_buffer, const VendorFrameVk& frame, std::string& why) {
  const auto cb = static_cast<VkCommandBuffer>(command_buffer);
  Feature& f = g_feature;
  const bool same = f.handle != nullptr && f.width == frame.colour.width &&
                    f.height == frame.colour.height && f.out_width == frame.output.width &&
                    f.out_height == frame.output.height && f.hdr == frame.hdr &&
                    f.depth_inverted == frame.depth_inverted;
  if (!same) {
    release(f);
    NVSDK_NGX_DLSS_Create_Params create{};
    create.Feature.InWidth = frame.colour.width;
    create.Feature.InHeight = frame.colour.height;
    create.Feature.InTargetWidth = frame.output.width;
    create.Feature.InTargetHeight = frame.output.height;
    // The quality mode only names a size ratio; the sizes above are what DLSS runs at.
    create.Feature.InPerfQualityValue = frame.colour.width == frame.output.width
                                            ? NVSDK_NGX_PerfQuality_Value_DLAA
                                            : NVSDK_NGX_PerfQuality_Value_MaxQuality;
    // Motion at the render size, the jitter not in it; DLSS meters the exposure itself.
    create.InFeatureCreateFlags =
        NVSDK_NGX_DLSS_Feature_Flags_MVLowRes | NVSDK_NGX_DLSS_Feature_Flags_AutoExposure |
        (frame.hdr ? NVSDK_NGX_DLSS_Feature_Flags_IsHDR : 0) |
        (frame.depth_inverted ? NVSDK_NGX_DLSS_Feature_Flags_DepthInverted : 0);
    const NVSDK_NGX_Result r = NGX_VULKAN_CREATE_DLSS_EXT1(static_cast<VkDevice>(device), cb, 1, 1,
                                                           &f.handle, f.params, &create);
    if (NVSDK_NGX_FAILED(r)) {
      f.handle = nullptr;
      why = "DLSS could not start for " + std::to_string(frame.colour.width) + "x" +
            std::to_string(frame.colour.height) + " to " + std::to_string(frame.output.width) +
            "x" + std::to_string(frame.output.height) + " (" + result_words(r) + ")";
      return false;
    }
    f.width = frame.colour.width;
    f.height = frame.colour.height;
    f.out_width = frame.output.width;
    f.out_height = frame.output.height;
    f.hdr = frame.hdr;
    f.depth_inverted = frame.depth_inverted;
  }
  NVSDK_NGX_Resource_VK colour = resource(frame.colour, false);
  NVSDK_NGX_Resource_VK depth = resource(frame.depth, false);
  NVSDK_NGX_Resource_VK motion = resource(frame.motion, false);
  NVSDK_NGX_Resource_VK output = resource(frame.output, true);
  NVSDK_NGX_VK_DLSS_Eval_Params eval{};
  eval.Feature.pInColor = &colour;
  eval.Feature.pInOutput = &output;
  eval.pInDepth = &depth;
  eval.pInMotionVectors = &motion;
  eval.InJitterOffsetX = frame.jitter[0];
  eval.InJitterOffsetY = frame.jitter[1];
  eval.InRenderSubrectDimensions = {frame.colour.width, frame.colour.height};
  eval.InReset = (frame.reset || !same) ? 1 : 0;
  eval.InMVScaleX = frame.motion_scale[0];
  eval.InMVScaleY = frame.motion_scale[1];
  const NVSDK_NGX_Result r = NGX_VULKAN_EVALUATE_DLSS_EXT(cb, f.handle, f.params, &eval);
  if (NVSDK_NGX_FAILED(r)) {
    why = "DLSS refused the frame (" + result_words(r) + ")";
    return false;
  }
  return true;
}

void close(void* device) {
  release(g_feature);
  if (g_feature.params != nullptr) NVSDK_NGX_VULKAN_DestroyParameters(g_feature.params);
  g_feature = {};
  NVSDK_NGX_VULKAN_Shutdown1(static_cast<VkDevice>(device));
}

constexpr VendorUpscalerVk kDlss{"dlss", extensions, open, evaluate, close};

// Registered when the program starts (the program links this library whole).
[[maybe_unused]] const bool kRegistered = [] {
  register_vendor_upscaler(&kDlss);
  return true;
}();

}  // namespace

}  // namespace ge::gpu
