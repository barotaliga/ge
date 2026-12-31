// The device's creation and its callbacks: the adapter request, the feature-tier table against
// wgpu::FeatureName, the validation toggles, the engine's Dawn platform (pipeline workers on every
// core, the pipeline cache on disk: gpu/dawn_platform.hpp), and the error, loss and log lines
// through core/output.
//
// ge:summary Device creation: adapter request, feature-tier mapping, toggles, error callbacks
// ge:keywords gpu device-creation request-adapter request-device feature-name toggles
// ge:keywords uncaptured-error device-lost logging-callback adapter-info dawn-platform
// ge:skill gpu
// ge:test tests/gpu_device_test.cpp
#include "gpu/device.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/output.hpp"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif

#if !defined(__EMSCRIPTEN__) && __has_include(<dawn/native/DawnNative.h>)
#define GE_DAWN_NATIVE 1
#include <dawn/native/DawnNative.h>

#include "gpu/dawn_platform.hpp"
#endif
#ifdef __EMSCRIPTEN__
#include "gpu/web_release.hpp"
#endif

namespace ge::gpu {

namespace out = core::output;

namespace {

// docs/rendering.md § Feature tiers, row for row, against the API's names.
constexpr std::array<wgpu::FeatureName, kFeatureCount> kFeatureNames = {
    wgpu::FeatureName::TimestampQuery,
    wgpu::FeatureName::IndirectFirstInstance,
    wgpu::FeatureName::MultiDrawIndirect,
    wgpu::FeatureName::Subgroups,
    wgpu::FeatureName::ShaderF16,
    wgpu::FeatureName::Float32Filterable,
    wgpu::FeatureName::TextureCompressionBC,
    wgpu::FeatureName::TextureCompressionASTC,
    wgpu::FeatureName::TextureCompressionETC2,
#if defined(__EMSCRIPTEN__)
    wgpu::FeatureName{},  // the browser's WebGPU has no transient attachments: never asked
    wgpu::FeatureName{},  // nor the resource table
#else
    wgpu::FeatureName::TransientAttachments,
    wgpu::FeatureName::ChromiumExperimentalSamplingResourceTable,
#endif
    wgpu::FeatureName::SubgroupSizeControl,
// The native side path's hand-over, in the memory and fence each platform's native API shares.
#if defined(__EMSCRIPTEN__)
    wgpu::FeatureName{},
    wgpu::FeatureName{},
#elif defined(__APPLE__)
    wgpu::FeatureName::SharedTextureMemoryIOSurface,
    wgpu::FeatureName::SharedFenceMTLSharedEvent,
#elif defined(_WIN32)
    wgpu::FeatureName::SharedTextureMemoryDXGISharedHandle,
    wgpu::FeatureName::SharedFenceDXGISharedHandle,
#else
    wgpu::FeatureName::SharedTextureMemoryOpaqueFD,
    wgpu::FeatureName::SharedFenceVkSemaphoreOpaqueFD,
#endif
};

std::string_view backend_name(wgpu::BackendType b) {
  switch (b) {
    case wgpu::BackendType::Vulkan:
      return "vulkan";
    case wgpu::BackendType::Metal:
      return "metal";
    case wgpu::BackendType::D3D12:
      return "d3d12";
    case wgpu::BackendType::D3D11:
      return "d3d11";
    case wgpu::BackendType::OpenGL:
      return "opengl";
    case wgpu::BackendType::OpenGLES:
      return "opengles";
    case wgpu::BackendType::Null:
      return "null";
    default:
      return "unknown";
  }
}

std::string_view error_kind(wgpu::ErrorType t) {
  switch (t) {
    case wgpu::ErrorType::Validation:
      return "validation error";
    case wgpu::ErrorType::OutOfMemory:
      return "out of memory";
    case wgpu::ErrorType::Internal:
      return "internal error";
    default:
      return "error";
  }
}

wgpu::Adapter request_adapter(wgpu::Instance& instance, bool fallback) {
  wgpu::RequestAdapterOptions options{};
  options.powerPreference = wgpu::PowerPreference::HighPerformance;
  options.forceFallbackAdapter = fallback;
#if !defined(__EMSCRIPTEN__)
  // Dawn lists an experimental feature (the sampling resource table, bindless's tier: M105g) only
  // on an adapter that allows unsafe APIs. Allowing them turns nothing on: a feature is still on
  // only when the device asks for it, and the tiers ask only for what has a missing path.
  static constexpr const char* kUnsafe[] = {"allow_unsafe_apis"};
  wgpu::DawnTogglesDescriptor toggles{};
  toggles.enabledToggleCount = 1;
  toggles.enabledToggles = kUnsafe;
  options.nextInChain = &toggles;
#endif
  wgpu::Adapter adapter;
  instance.WaitAny(instance.RequestAdapter(&options, wgpu::CallbackMode::WaitAnyOnly,
                                           [&adapter](wgpu::RequestAdapterStatus status,
                                                      wgpu::Adapter a, wgpu::StringView) {
                                             if (status == wgpu::RequestAdapterStatus::Success) {
                                               adapter = std::move(a);
                                             }
                                           }),
                   UINT64_MAX);
  return adapter;
}

#if defined(_WIN32)
// Dawn opens a library at each of its search paths plus the name, the last path being none, and
// Windows refuses a bare name with the flags Dawn passes (error 87). So d3dcompiler_47.dll and
// vulkan-1.dll load only from a path named in full: System32, ending in its separator.
std::string system32_dir() {
  char dir[MAX_PATH];
  const UINT n = GetSystemDirectoryA(dir, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) return {};
  return std::string(dir, n) + "\\";
}
#endif

// Whether an environment variable holds `want` (MSVC deprecates std::getenv for its own).
bool env_is(const char* name, const char* want) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  const bool on = _dupenv_s(&v, &n, name) == 0 && v != nullptr && std::strcmp(v, want) == 0;
  std::free(v);
  return on;
#else
  const char* v = std::getenv(name);
  return v && std::strcmp(v, want) == 0;
#endif
}

bool env_on(const char* name) { return env_is(name, "1"); }

// An environment variable's text, empty when unset.
std::string env_text(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  std::string out = _dupenv_s(&v, &n, name) == 0 && v != nullptr ? v : "";
  std::free(v);
  return out;
#else
  const char* v = std::getenv(name);
  return v ? v : "";
#endif
}

}  // namespace

std::string to_string(wgpu::StringView s) {
  if (!s.data) return {};
  if (s.length == wgpu::kStrlen) return std::string(s.data);
  return std::string(s.data, s.length);
}

std::string_view feature_name(Feature f) {
  static constexpr std::array<std::string_view, kFeatureCount> kNames = {
      "timestamp-query",
      "indirect-first-instance",
      "multi-draw-indirect",
      "subgroups",
      "shader-f16",
      "float32-filterable",
      "texture-compression-bc",
      "texture-compression-astc",
      "texture-compression-etc2",
      "transient-attachments",
      "resource-table",
      "subgroup-size-control",
      "shared-texture",
      "shared-fence",
  };
  const int i = static_cast<int>(f);
  return i >= 0 && i < kFeatureCount ? kNames[i] : "unknown";
}

std::unique_ptr<Device> create_device(const DeviceOptions& options) {
  // GE_GPU_OFF=1 makes no device, so GPU tests and labs skip as on a machine with no adapter. CI's
  // Windows row sets it: its runner's adapter (no GPU, drawn on the CPU) runs the GPU labs past the
  // row's time limit.
  if (env_on("GE_GPU_OFF")) {
    out::info(
        "gpu: no device: GE_GPU_OFF=1 is set; unset it to use this machine's adapter; skill: gpu.");
    return nullptr;
  }
  auto dev = std::make_unique<Device>();
  static constexpr wgpu::InstanceFeatureName kTimedWait = wgpu::InstanceFeatureName::TimedWaitAny;
  wgpu::InstanceDescriptor instance_desc{};
  instance_desc.requiredFeatureCount = 1;
  instance_desc.requiredFeatures = &kTimedWait;
#if GE_DAWN_NATIVE
  // The engine's platform: pipelines compile on every hardware thread (gpu/dawn_platform.hpp).
  dawn::native::DawnInstanceDescriptor dawn_desc;
  dawn_desc.platform = dawn_platform();
#if defined(_WIN32)
  const std::string system32 = system32_dir();
  std::string_view search_paths[] = {system32};
  dawn_desc.additionalRuntimeSearchPaths = search_paths;
#endif
  instance_desc.nextInChain = &dawn_desc;
#endif
  dev->instance = wgpu::CreateInstance(&instance_desc);
  if (!dev->instance) {
    out::error(
        "gpu: wgpuCreateInstance failed. The Dawn library is broken or mislinked; "
        "reconfigure (cmake/Dawn.cmake) and rebuild; skill: gpu.");
    return nullptr;
  }

  dev->adapter = request_adapter(dev->instance, false);
  if (!dev->adapter) dev->adapter = request_adapter(dev->instance, true);
  if (!dev->adapter) {
    out::error(
        "gpu: no adapter. This machine has no GPU driver and no software one. On Linux "
        "install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers) for lavapipe; "
        "docs/rendering.md § Where it is developed; skill: gpu.");
    return nullptr;
  }
  wgpu::AdapterInfo info;
  dev->adapter.GetInfo(&info);
  dev->report.name = to_string(info.device);
  dev->report.driver = to_string(info.description);
  dev->report.backend = std::string(backend_name(info.backendType));
  dev->report.software = info.adapterType == wgpu::AdapterType::CPU;
  dev->report.vendor_id = info.vendorID;
  dev->report.device_id = info.deviceID;
  dev->adapter.GetLimits(&dev->limits);

  std::vector<wgpu::FeatureName> wanted;
  for (int i = 0; i < kFeatureCount; ++i) {
    if (options.force_off[i] || kFeatureNames[i] == wgpu::FeatureName{} ||
        !dev->adapter.HasFeature(kFeatureNames[i])) {
      continue;
    }
#if defined(__EMSCRIPTEN__)
    // A page's timers are coarse by design, and a split pass's "no write" index does not cross
    // into the browser's API: the web build times nothing.
    if (static_cast<Feature>(i) == Feature::timestamp_query) continue;
#endif
    wanted.push_back(kFeatureNames[i]);
    dev->features.on[i] = true;
  }

  // The browser's own limits or the adapter's best (a null below asks for WebGPU's defaults);
  // a run on the browser's limits is a check, so its validation is always on.
  const bool default_limits = options.default_limits || env_is("GE_GPU_LIMITS", "default");
  dev->validation = default_limits ? true
                    : options.validation < 0
#ifdef NDEBUG
                        ? false
#else
                        ? true
#endif
                        : options.validation != 0;
#if !defined(__EMSCRIPTEN__)
  // GE_GPU_LABELS=1: our passes' and objects' labels handed down to the backend, so a native GPU
  // tool (Instruments' Metal System Trace, Xcode's frame capture, PIX, RenderDoc) names each pass
  // as the frame's table does; off by default, as a label costs each object a string to the driver.
  static constexpr const char* kNoChecksLabels[] = {"skip_validation", "disable_robustness",
                                                    "use_user_defined_labels_in_backend"};
  static constexpr const char* kLabels[] = {"use_user_defined_labels_in_backend"};
  const bool labels = env_on("GE_GPU_LABELS");
  static constexpr const char* kNoChecks[] = {"skip_validation", "disable_robustness"};
  // Dawn rounds every timestamp down to 2^16 ns by default (a browser's guard against timing
  // attacks), which leaves a pass's GPU time in steps of 0.0655 ms: the engine times its own
  // frames, so the timers keep their full precision.
  static constexpr const char* kFullTimers[] = {"timestamp_quantization"};
  wgpu::DawnTogglesDescriptor toggles{};
  if (!dev->validation) {
    toggles.enabledToggleCount = labels ? 3 : 2;
    toggles.enabledToggles = labels ? kNoChecksLabels : kNoChecks;
  } else if (labels) {
    toggles.enabledToggleCount = 1;
    toggles.enabledToggles = kLabels;
  }
  toggles.disabledToggleCount = 1;
  toggles.disabledToggles = kFullTimers;
#endif

  const std::string label(options.label);
  wgpu::DeviceDescriptor desc{};
#if !defined(__EMSCRIPTEN__)
  desc.nextInChain = &toggles;  // the browser takes no toggles: its own checks always run
#endif
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.requiredFeatureCount = wanted.size();
  desc.requiredFeatures = wanted.data();
  // GE_GPU_STORAGE_MIB=<n>: the largest storage binding held to n MiB, so a run here meets the
  // cap a smaller GPU has (Apple's 128 MiB) without the rest of the browser's limits.
  if (const std::string mib = env_text("GE_GPU_STORAGE_MIB"); !mib.empty() && !default_limits) {
    const uint64_t cap = std::strtoull(mib.c_str(), nullptr, 10) << 20;
    if (cap > 0 && cap < dev->limits.maxStorageBufferBindingSize) {
      dev->limits.maxStorageBufferBindingSize = cap;
      out::info("gpu: the largest storage binding held to " + mib + " MiB (GE_GPU_STORAGE_MIB)");
    }
  }
  dev->limits.maxStorageBuffersPerShaderStage =
      std::min(dev->limits.maxStorageBuffersPerShaderStage, kStorageBuffersAStage);
  desc.requiredLimits = default_limits ? nullptr : &dev->limits;
  Device* self = dev.get();
  desc.SetUncapturedErrorCallback(
      [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message, Device* d) {
        d->errors.fetch_add(1);
        out::error("gpu: " + std::string(error_kind(type)) + ": " + to_string(message) +
                   " The message names the object by its label: fix the call that made or "
                   "used it; skill: gpu.");
      },
      self);
  desc.SetDeviceLostCallback(
      wgpu::CallbackMode::AllowSpontaneous,
      [](const wgpu::Device&, wgpu::DeviceLostReason reason, wgpu::StringView message, Device* d) {
        if (reason == wgpu::DeviceLostReason::Destroyed ||
            reason == wgpu::DeviceLostReason::CallbackCancelled) {
          return;  // our own teardown
        }
        d->lost.store(true);
        out::error("gpu: the device was lost: " + to_string(message) +
                   " A driver reset or a hang in a pass; recreate the device, and if it "
                   "repeats, capture the pass that ran last; skill: gpu.");
      },
      self);

  dev->instance.WaitAny(
      dev->adapter.RequestDevice(
          &desc, wgpu::CallbackMode::WaitAnyOnly,
          [self](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView msg) {
            if (status == wgpu::RequestDeviceStatus::Success) {
              self->device = std::move(device);
            } else {
              out::error("gpu: requestDevice failed: " + to_string(msg) +
                         " A required limit or feature the adapter lacks; skill: gpu.");
            }
          }),
      UINT64_MAX);
  if (!dev->device) return nullptr;
#if defined(__EMSCRIPTEN__)
  web_release_install();  // before anything is made: a page frees nothing by itself
#else
  dev->device.SetLoggingCallback([](wgpu::LoggingType type, wgpu::StringView message) {
    if (type == wgpu::LoggingType::Warning || type == wgpu::LoggingType::Error) {
      out::warn("gpu: dawn: " + to_string(message) + " (skill: gpu)");
    } else {
      out::debug("gpu: dawn: " + to_string(message));
    }
  });
#endif
  if (default_limits) dev->device.GetLimits(&dev->limits);  // what the device really has
  dev->queue = dev->device.GetQueue();
  out::info("gpu: adapter " + adapter_line(*dev));
  return dev;
}

void end_load(Device& device) { device.loading = false; }
void begin_load(Device& device) { device.loading = true; }

void wait(Device& device, wgpu::Future future) { device.instance.WaitAny(future, UINT64_MAX); }

wgpu::RenderPassEncoder begin_render_pass(wgpu::CommandEncoder& encoder,
                                          const wgpu::RenderPassDescriptor& desc) {
  if (!desc.depthStencilAttachment || !std::isnan(desc.depthStencilAttachment->depthClearValue)) {
    return encoder.BeginRenderPass(&desc);
  }
  wgpu::RenderPassDepthStencilAttachment depth = *desc.depthStencilAttachment;
  depth.depthClearValue = 0.0f;  // read only when it clears, and then it was set
  wgpu::RenderPassDescriptor d = desc;
  d.depthStencilAttachment = &depth;
  return encoder.BeginRenderPass(&d);
}

std::string adapter_line(const Device& d) {
  std::string line = d.report.name + " / " + d.report.driver + " / " + d.report.backend;
  if (d.report.software) line += " (software)";
  std::string on;
  for (int i = 0; i < kFeatureCount; ++i) {
    if (!d.features.on[i]) continue;
    if (!on.empty()) on += ",";
    on += feature_name(static_cast<Feature>(i));
  }
  return line + " / features: " + (on.empty() ? "none" : on) +
         (d.validation ? " / validation on" : " / validation off");
}

}  // namespace ge::gpu
