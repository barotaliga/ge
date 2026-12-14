// The GPU vendor's low-latency mode (vendor_latency.hpp).
//
// AMD's driver for Direct3D 12 answers an extension interface for Anti-Lag 2: its DLL, loaded
// with the driver, makes it for a D3D12 device, and one call carries the state (on or off, a
// frame cap) and, with no state, the wait itself. The interface's id and the state block's layout
// are fixed by the driver; they are as AMD's Anti-Lag 2 SDK publishes them (Copyright (C) 2024
// Advanced Micro Devices, Inc., MIT).
//
// NVIDIA's driver answers Reflex for Direct3D 12 through NVAPI: its DLL, installed with the driver,
// hands out each call by a fixed id, and Reflex is a sleep mode set on the device, a sleep before
// the frame starts and marks of the frame's moments. The ids and the blocks' layouts are fixed by
// the driver; they are as NVIDIA's NVAPI publishes them (Copyright (c) 2024 NVIDIA CORPORATION &
// AFFILIATES, MIT). AMD's mode is asked first; NVIDIA's where AMD's driver is not loaded.
//
// ge:summary AMD Anti-Lag 2 or NVIDIA Reflex through Dawn's D3D12 device; refused elsewhere
// ge:keywords anti-lag anti-lag-2 amdxc64 reflex nvapi vendor-latency
// ge:skill gpu
#include "gpu/vendor_latency.hpp"

#if defined(_WIN32) && __has_include(<dawn/native/D3D12Backend.h>)
#define GE_VENDOR_LATENCY_D3D12 1
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d12.h>
#include <dawn/native/D3D12Backend.h>
#include <windows.h>
#endif

namespace ge::gpu {

#if GE_VENDOR_LATENCY_D3D12
namespace {

// The driver's Anti-Lag interface: IUnknown and one call.
struct AntiLagApi : IUnknown {
  virtual HRESULT STDMETHODCALLTYPE UpdateAntiLagState(void* state) = 0;
};
constexpr GUID kAntiLagApiId = {
    0x44085fbe, 0xe839, 0x40c5, {0xbf, 0x38, 0x0e, 0xbc, 0x5a, 0xb4, 0xd0, 0xa6}};

// The state block, version 1: mode 1 on, 2 off; a frame cap of 0 caps nothing.
struct AntiLagState {
  unsigned int size;
  unsigned int version;
  unsigned int mode;
  const char* control;
  unsigned int control_length;
  unsigned int max_fps;
};
static_assert(sizeof(AntiLagState) == 32, "the driver reads a 32-byte state block");

using CreateInterface = HRESULT(__cdecl*)(IUnknown* outer, REFIID id, void** out);

HRESULT set_state(AntiLagApi* api, bool on) {
  AntiLagState s{};
  s.size = sizeof(s);
  s.version = 1;
  s.mode = on ? 1u : 2u;
  return api->UpdateAntiLagState(&s);
}

// NVAPI: one exported entry hands out every call by its id; 0 is success.
using NvQuery = void*(__cdecl*)(unsigned int id);
using NvInit = int(__cdecl*)();
using NvSetSleepMode = int(__cdecl*)(IUnknown* device, void* params);
using NvSleep = int(__cdecl*)(IUnknown* device);
using NvMarker = int(__cdecl*)(IUnknown* device, void* params);
constexpr unsigned int kNvInitialize = 0x0150e828;
constexpr unsigned int kNvSetSleepMode = 0xac1ca9e0;
constexpr unsigned int kNvSleep = 0x852cd1d2;
constexpr unsigned int kNvSetLatencyMarker = 0xd9984c05;

// The sleep mode, version 1: low latency on or off, no boost, no frame cap, the marks used.
struct NvSleepMode {
  unsigned int version;
  unsigned char low_latency;
  unsigned char boost;
  unsigned char pad[2];
  unsigned int minimum_interval_us;
  unsigned char use_markers;
  unsigned char use_min_queue_time;
  unsigned char reserved[30];
};
static_assert(sizeof(NvSleepMode) == 44, "the driver reads a 44-byte sleep mode block");

// A mark of the frame's moments, version 1.
struct NvMark {
  unsigned int version;
  unsigned long long frame;
  unsigned int type;
  unsigned long long reserved0;
  unsigned char reserved[56];
};
static_assert(sizeof(NvMark) == 88, "the driver reads an 88-byte mark block");

// A block's version word: its size, and the version above it.
constexpr unsigned int nv_version(unsigned int size) { return size | (1u << 16); }

constexpr unsigned int kNvSimulationStart = 0;
constexpr unsigned int kNvInputSample = 6;

struct Reflex {
  HMODULE dll = nullptr;
  NvSetSleepMode set_sleep_mode = nullptr;
  NvSleep sleep = nullptr;
  NvMarker marker = nullptr;
  unsigned long long frame = 0;

  int set_mode(IUnknown* device, bool on) const {
    NvSleepMode m{};
    m.version = nv_version(sizeof(m));
    m.low_latency = on ? 1 : 0;
    m.use_markers = on ? 1 : 0;
    return set_sleep_mode(device, &m);
  }
  void mark(IUnknown* device, unsigned int type) const {
    NvMark m{};
    m.version = nv_version(sizeof(m));
    m.frame = frame;
    m.type = type;
    marker(device, &m);
  }
};

// NVAPI's calls for Reflex, or false with the reason.
bool open_reflex(Reflex& r, std::string* why) {
  HMODULE dll = LoadLibraryA("nvapi64.dll");
  if (!dll) {
    if (why)
      *why =
          "no AMD (amdxc64.dll) or NVIDIA (nvapi64.dll) driver interface for its "
          "low-latency mode is installed";
    return false;
  }
  auto query = reinterpret_cast<NvQuery>(
      reinterpret_cast<void*>(GetProcAddress(dll, "nvapi_QueryInterface")));
  NvInit init = query ? reinterpret_cast<NvInit>(query(kNvInitialize)) : nullptr;
  if (query) {
    r.set_sleep_mode = reinterpret_cast<NvSetSleepMode>(query(kNvSetSleepMode));
    r.sleep = reinterpret_cast<NvSleep>(query(kNvSleep));
    r.marker = reinterpret_cast<NvMarker>(query(kNvSetLatencyMarker));
  }
  if (!init || !r.set_sleep_mode || !r.sleep || !r.marker || init() != 0) {
    FreeLibrary(dll);
    r = Reflex{};
    if (why) *why = "the NVIDIA driver offers no Reflex; update the driver";
    return false;
  }
  r.dll = dll;
  return true;
}

}  // namespace
#endif

struct VendorLatency::Impl {
#if GE_VENDOR_LATENCY_D3D12
  AntiLagApi* api = nullptr;
  Reflex reflex;
  Microsoft::WRL::ComPtr<ID3D12Device> device;  // Reflex's calls name the device
  bool on = false;
#endif
};

VendorLatency::VendorLatency() : impl_(std::make_unique<Impl>()) {}
VendorLatency::~VendorLatency() { close(); }

bool VendorLatency::open(Device& device, std::string* why) {
  close();
#if GE_VENDOR_LATENCY_D3D12
  if (device.report.backend != "d3d12") {
    if (why)
      *why = "Anti-Lag 2 and Reflex run on Direct3D 12; this device is " + device.report.backend;
    return false;
  }
  HMODULE driver = GetModuleHandleA("amdxc64.dll");
  if (!driver) {  // not AMD's driver: NVIDIA's Reflex, if its driver answers
    Microsoft::WRL::ComPtr<ID3D12Device> d3d =
        dawn::native::d3d12::GetD3D12Device(device.device.Get());
    Reflex r;
    if (!d3d || !open_reflex(r, why)) return false;
    if (r.set_mode(d3d.Get(), false) != 0) {
      FreeLibrary(r.dll);
      if (why) *why = "the NVIDIA driver refused Reflex on this GPU; update the driver";
      return false;
    }
    impl_->reflex = r;
    impl_->device = d3d;
    impl_->on = false;
    return true;
  }
  auto create = reinterpret_cast<CreateInterface>(
      reinterpret_cast<void*>(GetProcAddress(driver, "AmdExtD3DCreateInterface")));
  if (!create) {
    if (why) *why = "the AMD driver has no extension interface; update the driver for Anti-Lag 2";
    return false;
  }
  Microsoft::WRL::ComPtr<ID3D12Device> d3d =
      dawn::native::d3d12::GetD3D12Device(device.device.Get());
  AntiLagApi* api = nullptr;
  if (!d3d || create(d3d.Get(), kAntiLagApiId, reinterpret_cast<void**>(&api)) != S_OK || !api) {
    if (why) *why = "the AMD driver offers no Anti-Lag 2 on this GPU; update the driver";
    return false;
  }
  if (set_state(api, false) != S_OK) {
    api->Release();
    if (why) *why = "the AMD driver refused Anti-Lag 2's state; update the driver";
    return false;
  }
  impl_->api = api;
  impl_->on = false;
  return true;
#else
  (void)device;
  if (why) *why = "Anti-Lag 2 and Reflex run on Direct3D 12 under Windows only";
  return false;
#endif
}

void VendorLatency::before_input(bool on) {
#if GE_VENDOR_LATENCY_D3D12
  if (!impl_) return;
  if (impl_->reflex.dll) {
    Reflex& r = impl_->reflex;
    IUnknown* d = impl_->device.Get();
    if (impl_->on != on) {
      impl_->on = on;
      r.set_mode(d, on);
    }
    if (!on) return;
    ++r.frame;
    r.sleep(d);  // the wait until the frame should start
    r.mark(d, kNvSimulationStart);
    r.mark(d, kNvInputSample);
    return;
  }
  if (!impl_->api) return;
  if (impl_->on != on) {  // the state is set only when it changes, never every frame
    impl_->on = on;
    set_state(impl_->api, on);
  }
  impl_->api->UpdateAntiLagState(nullptr);  // the wait; nothing while the mode is off
#else
  (void)on;
#endif
}

void VendorLatency::close() {
#if GE_VENDOR_LATENCY_D3D12
  if (impl_ && impl_->api) {
    impl_->api->Release();
    impl_->api = nullptr;
    impl_->on = false;
  }
  if (impl_ && impl_->reflex.dll) {
    impl_->reflex.set_mode(impl_->device.Get(), false);
    FreeLibrary(impl_->reflex.dll);
    impl_->reflex = Reflex{};
    impl_->device.Reset();
    impl_->on = false;
  }
#endif
}

bool VendorLatency::opened() const {
#if GE_VENDOR_LATENCY_D3D12
  return impl_ && (impl_->api != nullptr || impl_->reflex.dll != nullptr);
#else
  return false;
#endif
}

const char* VendorLatency::name() const {
#if GE_VENDOR_LATENCY_D3D12
  if (impl_ && impl_->reflex.dll) return "reflex";
#endif
  return opened() ? "anti-lag 2" : "";
}

}  // namespace ge::gpu
