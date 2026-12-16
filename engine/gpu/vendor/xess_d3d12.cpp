// INTEL'S XESS ON THE DIRECT3D 12 SIDE DEVICE (M105k): Intel's super resolution, opened on the side
// device's ID3D12Device. Windows only: XeSS's Direct3D 12 library is what Intel ships for every
// GPU (its own and other vendors'). Built only into `ge_vendor_upscale` when the builder fetched
// the SDK (`-DGE_XESS=ON`, cmake/VendorUpscalers.cmake), linked only into MPL programs. Registers
// itself with the side device from a static initializer (gpu/native/vendor_upscaler.hpp).
//
// XeSS is set up for one output size and one quality mode, and a quality mode allows a range of
// input sizes: at the first frame, and whenever the frame's sizes or colour kind change, it is set
// up again with the mode whose range holds the render size (AA, native anti-aliasing, at the same
// size). The motion is at the render size and in pixels times `motion_scale`; the depth is read so
// low-resolution motion can be dilated; the exposure is metered by XeSS itself.
//
// ge:summary Intel's XeSS on the Direct3D 12 side device: the context, the mode for the sizes, upscaling
// ge:keywords gpu xess intel vendor-upscaler super-resolution native-side-path d3d12 windows
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#include <cstdint>
#include <string>

#include "gpu/native/vendor_upscaler.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <d3d12.h>

#include <xess/xess.h>
#include <xess/xess_d3d12.h>

namespace ge::gpu {

namespace {

// What the context was set up for: a frame of another shape sets it up again.
struct Shape {
  uint32_t width = 0, height = 0, out_width = 0, out_height = 0;
  bool hdr = false;
  bool depth_inverted = false;
  bool operator==(const Shape&) const = default;
};

struct Context {
  xess_context_handle_t handle = nullptr;
  Shape shape;
  bool ready = false;  // set up for `shape`
};
Context g_xess;

std::string result_words(xess_result_t r) {
  switch (r) {
    case XESS_RESULT_ERROR_UNSUPPORTED_DEVICE:
      return "this GPU has no XeSS";
    case XESS_RESULT_ERROR_UNSUPPORTED_DRIVER:
      return "the graphics driver is too old for XeSS: update it";
    case XESS_RESULT_ERROR_CANT_LOAD_LIBRARY:
      return "XeSS's library (libxess.dll) is missing beside the program";
    case XESS_RESULT_ERROR_DEVICE_OUT_OF_MEMORY:
      return "the GPU ran out of memory for XeSS";
    default:
      return "XeSS did not start (XeSS " + std::to_string(static_cast<int>(r)) + ")";
  }
}

bool open(void* device, std::string& why) {
  const xess_result_t r =
      xessD3D12CreateContext(static_cast<ID3D12Device*>(device), &g_xess.handle);
  if (r != XESS_RESULT_SUCCESS) {
    g_xess = {};
    why = result_words(r);
    return false;
  }
  if (xessIsOptimalDriver(g_xess.handle) == XESS_RESULT_WARNING_OLD_DRIVER) {
    xessDestroyContext(g_xess.handle);
    g_xess = {};
    why = "the graphics driver is too old for XeSS: update it";
    return false;
  }
  return true;
}

// The quality mode whose input range holds the render size; false when none does.
bool mode_for(const Shape& s, xess_quality_settings_t& mode) {
  if (s.width == s.out_width && s.height == s.out_height) {
    mode = XESS_QUALITY_SETTING_AA;
    return true;
  }
  const xess_2d_t out{s.out_width, s.out_height};
  constexpr xess_quality_settings_t kModes[] = {XESS_QUALITY_SETTING_ULTRA_QUALITY_PLUS,
                                                XESS_QUALITY_SETTING_ULTRA_QUALITY,
                                                XESS_QUALITY_SETTING_QUALITY,
                                                XESS_QUALITY_SETTING_BALANCED,
                                                XESS_QUALITY_SETTING_PERFORMANCE,
                                                XESS_QUALITY_SETTING_ULTRA_PERFORMANCE};
  for (const xess_quality_settings_t m : kModes) {
    xess_2d_t optimal{}, lo{}, hi{};
    if (xessGetOptimalInputResolution(g_xess.handle, &out, m, &optimal, &lo, &hi) !=
        XESS_RESULT_SUCCESS) {
      continue;
    }
    if (s.width >= lo.x && s.width <= hi.x && s.height >= lo.y && s.height <= hi.y) {
      mode = m;
      return true;
    }
  }
  return false;
}

std::string sizes(const Shape& s) {
  return std::to_string(s.width) + "x" + std::to_string(s.height) + " to " +
         std::to_string(s.out_width) + "x" + std::to_string(s.out_height);
}

bool set_up(const Shape& s, const float motion_scale[2], std::string& why) {
  xess_quality_settings_t mode{};
  if (!mode_for(s, mode)) {
    why = "XeSS has no mode for " + sizes(s) + ": pick another render scale";
    return false;
  }
  xess_d3d12_init_params_t init{};
  init.outputResolution = {s.out_width, s.out_height};
  init.qualitySetting = mode;
  init.initFlags = XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE |
                   (s.hdr ? 0u : static_cast<uint32_t>(XESS_INIT_FLAG_LDR_INPUT_COLOR)) |
                   (s.depth_inverted ? static_cast<uint32_t>(XESS_INIT_FLAG_INVERTED_DEPTH) : 0u);
  init.creationNodeMask = 1;
  init.visibleNodeMask = 1;
  const xess_result_t r = xessD3D12Init(g_xess.handle, &init);
  if (r != XESS_RESULT_SUCCESS) {
    why = "XeSS could not start for " + sizes(s) + " (" + result_words(r) + ")";
    return false;
  }
  xessSetVelocityScale(g_xess.handle, motion_scale[0], motion_scale[1]);
  return true;
}

ID3D12Resource* resource(const VendorImageD3D12& im) {
  return static_cast<ID3D12Resource*>(im.resource);
}

bool evaluate(void*, void* command_list, const VendorFrameD3D12& frame, std::string& why) {
  const Shape shape{frame.colour.width,  frame.colour.height, frame.output.width,
                    frame.output.height, frame.hdr,           frame.depth_inverted};
  const bool same = g_xess.ready && g_xess.shape == shape;
  if (!same) {
    g_xess.ready = false;
    if (!set_up(shape, frame.motion_scale, why)) return false;
    g_xess.shape = shape;
    g_xess.ready = true;
  } else {
    xessSetVelocityScale(g_xess.handle, frame.motion_scale[0], frame.motion_scale[1]);
  }
  xess_d3d12_execute_params_t run{};
  run.pColorTexture = resource(frame.colour);
  run.pVelocityTexture = resource(frame.motion);
  run.pDepthTexture = resource(frame.depth);
  run.pOutputTexture = resource(frame.output);
  run.jitterOffsetX = frame.jitter[0];
  run.jitterOffsetY = frame.jitter[1];
  run.exposureScale = 1.0f;
  run.resetHistory = (frame.reset || !same) ? 1u : 0u;
  run.inputWidth = frame.colour.width;
  run.inputHeight = frame.colour.height;
  const xess_result_t r =
      xessD3D12Execute(g_xess.handle, static_cast<ID3D12GraphicsCommandList*>(command_list), &run);
  if (r != XESS_RESULT_SUCCESS) {
    why = "XeSS refused the frame (" + result_words(r) + ")";
    return false;
  }
  return true;
}

void close(void*) {
  if (g_xess.handle != nullptr) xessDestroyContext(g_xess.handle);
  g_xess = {};
}

constexpr VendorUpscalerD3D12 kXess{"xess", open, evaluate, close};

// Registered when the program starts (the program links this library whole).
[[maybe_unused]] const bool kRegistered = [] {
  register_vendor_upscaler_d3d12(&kXess);
  return true;
}();

}  // namespace

}  // namespace ge::gpu
