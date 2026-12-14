// The vendors' upscalers' registry: the list each one adds itself to from a static initializer.
//
// ge:summary The vendors' closed upscalers' registry
// ge:keywords gpu vendor-upscaler register dlss
// ge:skill gpu
// ge:test tests/gpu_native_caps_test.cpp
#include "gpu/native/vendor_upscaler.hpp"

#include <vector>

namespace ge::gpu {

namespace {

// A function-local list, so a registration from another library's static initializer never runs
// before it is made.
std::vector<const VendorUpscalerVk*>& registry() {
  static std::vector<const VendorUpscalerVk*> list;
  return list;
}

}  // namespace

void register_vendor_upscaler(const VendorUpscalerVk* u) { registry().push_back(u); }

std::span<const VendorUpscalerVk* const> vendor_upscalers() { return registry(); }

}  // namespace ge::gpu
