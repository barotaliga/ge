// THE VENDOR'S LOW-LATENCY MODE on the device Dawn draws with: the GPU driver holds back the start
// of each frame so the player's input is read as late as the GPU can still finish the frame in
// time, which takes the queued frames' lag out where the engine's own gate (frame_gate.hpp) can
// only bound it. On Direct3D 12, asked for Dawn's D3D12 device: AMD's Anti-Lag 2 (the driver's own
// interface) or NVIDIA's Reflex (NVAPI's sleep mode, sleep and the frame's marks); on every other
// device and backend `open` refuses with the reason, and the frame gate's wait stays the
// low-latency mode (M105c). Both on Vulkan are the native presenter's (native/vulkan_side.hpp,
// `latency_sleep`).
//
//   VendorLatency vendor;
//   vendor.open(device, &why);       // once the device is made; false: no vendor mode here
//   vendor.before_input(on);         // every frame, just before the input is read
//
// ge:summary The GPU vendor's low-latency mode (Anti-Lag 2 or Reflex on D3D12),
// ge:summary asked before the input is read
// ge:keywords anti-lag anti-lag-2 reflex low-latency vendor-latency input-lag amd nvidia d3d12
// ge:keywords frame-pacing
// ge:skill gpu perf
// ge:test tests/gpu_vendor_latency_test.cpp
#pragma once

#include <memory>
#include <string>

#include "gpu/device.hpp"

namespace ge::gpu {

class VendorLatency {
 public:
  VendorLatency();
  ~VendorLatency();
  VendorLatency(const VendorLatency&) = delete;
  VendorLatency& operator=(const VendorLatency&) = delete;

  // Find the vendor's mode on the device's driver, off until `before_input(true)`. False with
  // `why` where there is none (another backend or vendor, an old driver, a build without it).
  bool open(Device& device, std::string* why);
  // Just before the frame's input is read: with `on`, the driver waits until the frame should
  // start; without, the mode is off and the call returns at once. Nothing when not open.
  void before_input(bool on);
  // Let the driver's interface go (before the device is made again).
  void close();
  bool opened() const;
  // "anti-lag 2" or "reflex" while open, else "".
  const char* name() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace ge::gpu
