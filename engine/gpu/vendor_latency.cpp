// The GPU vendor's low-latency mode (vendor_latency.hpp).
//
// AMD's driver for Direct3D 12 answers an extension interface for Anti-Lag 2: its DLL, loaded
// with the driver, makes it for a D3D12 device, and one call carries the state (on or off, a
// frame cap) and, with no state, the wait itself. The interface's id and the state block's layout
// are fixed by the driver; they are as AMD's Anti-Lag 2 SDK publishes them (Copyright (C) 2024
// Advanced Micro Devices, Inc., MIT).
//
// ge:summary AMD Anti-Lag 2 through Dawn's D3D12 device; refused with the reason elsewhere
// ge:keywords anti-lag anti-lag-2 amdxc64 vendor-latency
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

}  // namespace
#endif

struct VendorLatency::Impl {
#if GE_VENDOR_LATENCY_D3D12
  AntiLagApi* api = nullptr;
  bool on = false;
#endif
};

VendorLatency::VendorLatency() : impl_(std::make_unique<Impl>()) {}
VendorLatency::~VendorLatency() { close(); }

bool VendorLatency::open(Device& device, std::string* why) {
  close();
#if GE_VENDOR_LATENCY_D3D12
  if (device.report.backend != "d3d12") {
    if (why) *why = "Anti-Lag 2 runs on Direct3D 12; this device is " + device.report.backend;
    return false;
  }
  HMODULE driver = GetModuleHandleA("amdxc64.dll");
  if (!driver) {
    if (why) *why = "no AMD Direct3D 12 driver is loaded (amdxc64.dll), so no Anti-Lag 2";
    return false;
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
  if (why) *why = "Anti-Lag 2 runs on Direct3D 12 under Windows only";
  return false;
#endif
}

void VendorLatency::before_input(bool on) {
#if GE_VENDOR_LATENCY_D3D12
  if (!impl_ || !impl_->api) return;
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
#endif
}

bool VendorLatency::opened() const {
#if GE_VENDOR_LATENCY_D3D12
  return impl_ && impl_->api != nullptr;
#else
  return false;
#endif
}

const char* VendorLatency::name() const { return opened() ? "anti-lag 2" : ""; }

}  // namespace ge::gpu
