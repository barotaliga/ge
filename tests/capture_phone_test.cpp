// Upright video for a phone (engine/capture/phone.hpp).
//
// ge:summary Tests: the lens turned on its side keeps people's size; the clear area; the limits
// ge:keywords test phone upright portrait turned safe-area
// ge:skill replay testing
// ge:test tests/capture_phone_test.cpp
#include <cmath>

#include "capture/phone.hpp"
#include "check.hpp"

namespace cap = ge::capture;

TEST(the_camera_on_its_side) {
  // Something a tenth of the wide picture's height is as many pixels upright.
  const double wide = 1.0, up = cap::turned_fov_y(wide);
  const double of_wide = 0.1 / std::tan(wide / 2) * 1080, of_up = 0.1 / std::tan(up / 2) * 1920;
  CHECK(std::fabs(of_wide - of_up) < 1e-6);
  CHECK(cap::upright(1080, 1920) && !cap::upright(1920, 1080) && !cap::upright(1080, 1080));
}

TEST(clear_of_what_the_sites_lay_over_it) {
  CHECK(std::fabs(cap::clear_y(0) - 0.14) < 1e-9 && std::fabs(cap::clear_y(1) - 0.65) < 1e-9);
  CHECK(cap::phone_limits(180).empty() && !cap::phone_limits(181).empty());
  CHECK(cap::phone_limits(1000).find("No site") == 0);
}
