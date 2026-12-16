// NVIDIA'S DLSS, WHAT ITS TWO HALVES SHARE (M105k): the Vulkan half (dlss.cpp) and the Direct3D 12
// half (dlss_d3d12.cpp) open the same NGX library with the same project id, find DLSS's run-time
// library in the program's own folder, write NGX's logs under the temporary folder's `ge-ngx`, and
// say a failure in the same player's words. Built only with the SDK (`-DGE_DLSS=ON`).
//
// ge:summary NVIDIA's DLSS: the project id, the program's folder and NGX's results in words
// ge:keywords gpu dlss ngx nvidia vendor-upscaler result-words project-id
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#pragma once

#include <compare>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <nvsdk_ngx_defs.h>
#include <nvsdk_ngx_params.h>

namespace ge::gpu::dlss {

// This engine's project id for NGX's custom-engine route (a fixed GUID, not a game's).
inline constexpr const char* kProjectId = "b53befbe-d2f8-4bdd-85ec-55d6e28989e1";

// The folder the program runs from, where the build copied DLSS's run-time library.
inline std::filesystem::path program_folder() {
#if defined(_WIN32)
  wchar_t path[MAX_PATH] = {};
  const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
  if (n > 0 && n < MAX_PATH) return std::filesystem::path(path).parent_path();
#elif defined(__linux__)
  std::error_code ec;
  const std::filesystem::path exe = std::filesystem::read_symlink("/proc/self/exe", ec);
  if (!ec) return exe.parent_path();
#endif
  return std::filesystem::current_path();
}

// The folder NGX writes its logs to, made if missing.
inline std::filesystem::path log_folder() {
  const std::filesystem::path logs = std::filesystem::temp_directory_path() / "ge-ngx";
  std::error_code ec;
  std::filesystem::create_directories(logs, ec);
  return logs;
}

inline std::string result_words(NVSDK_NGX_Result r) {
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

// What DLSS's feature was made for: a frame of another shape makes it again.
struct Shape {
  uint32_t width = 0, height = 0, out_width = 0, out_height = 0;
  bool hdr = false;
  bool depth_inverted = false;
  bool operator==(const Shape&) const = default;
};

// The shape of a frame of either side device (VendorFrameVk, VendorFrameD3D12).
template <class Frame>
Shape shape_of(const Frame& f) {
  return {f.colour.width,  f.colour.height, f.output.width,
          f.output.height, f.hdr,           f.depth_inverted};
}

inline NVSDK_NGX_DLSS_Create_Params create_params(const Shape& s) {
  NVSDK_NGX_DLSS_Create_Params create{};
  create.Feature.InWidth = s.width;
  create.Feature.InHeight = s.height;
  create.Feature.InTargetWidth = s.out_width;
  create.Feature.InTargetHeight = s.out_height;
  // The quality mode only names a size ratio; the sizes above are what DLSS runs at.
  create.Feature.InPerfQualityValue = s.width == s.out_width
                                          ? NVSDK_NGX_PerfQuality_Value_DLAA
                                          : NVSDK_NGX_PerfQuality_Value_MaxQuality;
  // Motion at the render size, the jitter not in it; DLSS meters the exposure itself.
  create.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                                NVSDK_NGX_DLSS_Feature_Flags_AutoExposure |
                                (s.hdr ? NVSDK_NGX_DLSS_Feature_Flags_IsHDR : 0) |
                                (s.depth_inverted ? NVSDK_NGX_DLSS_Feature_Flags_DepthInverted : 0);
  return create;
}

inline std::string start_words(const Shape& s, NVSDK_NGX_Result r) {
  return "DLSS could not start for " + std::to_string(s.width) + "x" + std::to_string(s.height) +
         " to " + std::to_string(s.out_width) + "x" + std::to_string(s.out_height) + " (" +
         result_words(r) + ")";
}

}  // namespace ge::gpu::dlss
