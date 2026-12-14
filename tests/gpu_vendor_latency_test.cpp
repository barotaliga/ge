// The GPU vendor's low-latency mode (engine/gpu/vendor_latency.hpp) on the test adapter.
//
// ge:summary Tests the vendor's low-latency mode: open on an AMD or NVIDIA D3D12 device,
// ge:summary refused with a reason elsewhere
// ge:keywords test anti-lag anti-lag-2 vendor-latency low-latency
// ge:skill gpu testing
#include "gpu/vendor_latency.hpp"

#include <string>

#include "check.hpp"
#include "gpu_support.hpp"

TEST(the_vendor_mode_opens_on_its_driver_or_says_why_not) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::VendorLatency vendor;
  CHECK(!vendor.opened());
  CHECK(std::string(vendor.name()).empty());
  vendor.before_input(true);  // not open: nothing
  std::string why;
  const bool open = vendor.open(*d, &why);
  if (open) {  // an AMD or NVIDIA GPU on Direct3D 12
    CHECK(vendor.opened());
    const std::string name = vendor.name();
    CHECK(name == "anti-lag 2" || name == "reflex");
    for (int i = 0; i < 3; i++) vendor.before_input(true);
    vendor.before_input(false);
    vendor.close();
    CHECK(!vendor.opened());
  } else {
    CHECK(!why.empty());
    CHECK(!vendor.opened());
    vendor.before_input(true);
    vendor.before_input(false);
  }
}
