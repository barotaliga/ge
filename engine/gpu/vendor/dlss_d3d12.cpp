// NVIDIA'S DLSS ON THE DIRECT3D 12 SIDE DEVICE (M105k): Windows's half of DLSS. NVIDIA's NGX opened
// on the side device's ID3D12Device and asked whether its super resolution runs on this GPU and
// driver. Built only into `ge_vendor_upscale` on Windows when the builder fetched the SDK
// (`-DGE_DLSS=ON`, cmake/VendorUpscalers.cmake), linked only into MPL programs. Registers itself
// with the side device from a static initializer (gpu/native/vendor_upscaler.hpp).
//
// Each frame (`evaluate`) is recorded into the side device's command list, the inputs in
// NON_PIXEL_SHADER_RESOURCE and the output in UNORDERED_ACCESS (d3d12_side.cpp's `upscale` moves
// them). The feature is made in that same list at the first frame and made again when the frame's
// shape changes (dlss_words.hpp); it is released when the device closes.
//
// ge:summary NVIDIA's DLSS on the Direct3D 12 side device (NGX): opened, its feature made, upscaling
// ge:keywords gpu dlss ngx nvidia vendor-upscaler super-resolution native-side-path d3d12 windows
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#include <string>

#include "gpu/native/vendor_upscaler.hpp"
#include "gpu/vendor/dlss_words.hpp"

#include <d3d12.h>

#include <nvsdk_ngx.h>
#include <nvsdk_ngx_helpers.h>

namespace ge::gpu {

namespace {

// The one feature in use: the side device opens DLSS once per process.
struct Feature {
  NVSDK_NGX_Handle* handle = nullptr;
  NVSDK_NGX_Parameter* params = nullptr;
  dlss::Shape shape;
};
Feature g_feature;

void release(Feature& f) {
  if (f.handle != nullptr) NVSDK_NGX_D3D12_ReleaseFeature(f.handle);
  f.handle = nullptr;
}

bool open(void* device, std::string& why) {
  auto* d3d = static_cast<ID3D12Device*>(device);
  const std::wstring logs = dlss::log_folder().wstring();
  const std::wstring folder = dlss::program_folder().wstring();
  const wchar_t* paths[] = {folder.c_str()};
  NVSDK_NGX_FeatureCommonInfo info{};
  info.PathListInfo.Path = paths;
  info.PathListInfo.Length = 1;
  const NVSDK_NGX_Result r = NVSDK_NGX_D3D12_Init_with_ProjectID(
      dlss::kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, "1", logs.c_str(), d3d, &info);
  if (NVSDK_NGX_FAILED(r)) {
    why = dlss::result_words(r);
    return false;
  }
  NVSDK_NGX_Parameter* caps = nullptr;
  int available = 0, needs_driver = 0;
  if (NVSDK_NGX_SUCCEED(NVSDK_NGX_D3D12_GetCapabilityParameters(&caps)) && caps != nullptr) {
    NVSDK_NGX_Parameter_GetI(caps, NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    NVSDK_NGX_Parameter_GetI(caps, NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver,
                             &needs_driver);
    NVSDK_NGX_D3D12_DestroyParameters(caps);
  }
  if (available == 0 || NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_AllocateParameters(&g_feature.params))) {
    why = needs_driver != 0 ? "the NVIDIA driver is too old for DLSS: update it"
                            : "this GPU has no DLSS";
    NVSDK_NGX_D3D12_Shutdown1(d3d);
    return false;
  }
  return true;
}

ID3D12Resource* resource(const VendorImageD3D12& im) {
  return static_cast<ID3D12Resource*>(im.resource);
}

bool evaluate(void*, void* command_list, const VendorFrameD3D12& frame, std::string& why) {
  auto* cl = static_cast<ID3D12GraphicsCommandList*>(command_list);
  Feature& f = g_feature;
  const dlss::Shape shape = dlss::shape_of(frame);
  const bool same = f.handle != nullptr && f.shape == shape;
  if (!same) {
    release(f);
    NVSDK_NGX_DLSS_Create_Params create = dlss::create_params(shape);
    const NVSDK_NGX_Result r = NGX_D3D12_CREATE_DLSS_EXT(cl, 1, 1, &f.handle, f.params, &create);
    if (NVSDK_NGX_FAILED(r)) {
      f.handle = nullptr;
      why = dlss::start_words(shape, r);
      return false;
    }
    f.shape = shape;
  }
  NVSDK_NGX_D3D12_DLSS_Eval_Params eval{};
  eval.Feature.pInColor = resource(frame.colour);
  eval.Feature.pInOutput = resource(frame.output);
  eval.pInDepth = resource(frame.depth);
  eval.pInMotionVectors = resource(frame.motion);
  eval.InJitterOffsetX = frame.jitter[0];
  eval.InJitterOffsetY = frame.jitter[1];
  eval.InRenderSubrectDimensions = {frame.colour.width, frame.colour.height};
  eval.InReset = (frame.reset || !same) ? 1 : 0;
  eval.InMVScaleX = frame.motion_scale[0];
  eval.InMVScaleY = frame.motion_scale[1];
  const NVSDK_NGX_Result r = NGX_D3D12_EVALUATE_DLSS_EXT(cl, f.handle, f.params, &eval);
  if (NVSDK_NGX_FAILED(r)) {
    why = "DLSS refused the frame (" + dlss::result_words(r) + ")";
    return false;
  }
  return true;
}

void close(void* device) {
  release(g_feature);
  if (g_feature.params != nullptr) NVSDK_NGX_D3D12_DestroyParameters(g_feature.params);
  g_feature = {};
  NVSDK_NGX_D3D12_Shutdown1(static_cast<ID3D12Device*>(device));
}

constexpr VendorUpscalerD3D12 kDlss{"dlss", open, evaluate, close};

// Registered when the program starts (the program links this library whole).
[[maybe_unused]] const bool kRegistered = [] {
  register_vendor_upscaler_d3d12(&kDlss);
  return true;
}();

}  // namespace

}  // namespace ge::gpu
