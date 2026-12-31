// games/shooters_edge/client/tv/xray.hpp: demo_xray's cvars bound with their defaults (off, white,
// 2000 units), and the colour and range read as the frame draws them.
//
// ge:summary Test: demo_xray's settings, their defaults and how the colour and range read
// ge:keywords test demo_xray demo_xray_color demo_xray_range xray_read through-walls
// ge:skill shooter testing
#include <cmath>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/tv/xray.hpp"

namespace cl = shooters_edge::client;

TEST(demo_xray_is_off_white_and_2000_units_by_default) {
  ge::console::Console console;
  cl::XraySettings s;
  cl::bind_xray_cvars(console, s);
  CHECK(s.mode == 0);
  CHECK(s.colour == "255 255 255");
  CHECK(s.range == 2000);
  const cl::XrayRead r = cl::xray_read(s);
  CHECK(r.mode == 0);
  CHECK(r.colour[0] == 1 && r.colour[1] == 1 && r.colour[2] == 1 && r.colour[3] == 1);
  CHECK(std::fabs(r.range_m - 50) < 1e-9);  // 2000 units of 2.5 cm
  console.execute("demo_xray 3; demo_xray_color \"255 0 51\"; demo_xray_range 0");
  CHECK(s.mode == 3);
  const cl::XrayRead red = cl::xray_read(s);
  CHECK(red.mode == 3 && red.colour[0] == 1 && red.colour[1] == 0);
  CHECK(std::fabs(red.colour[2] - 0.2f) < 1e-6f);
  CHECK(red.range_m == 0);
}

TEST(demo_xray_color_reads_a_grey_and_falls_back_to_white) {
  cl::XraySettings s;
  s.colour = "128";
  cl::XrayRead r = cl::xray_read(s);
  CHECK(r.colour[0] == r.colour[1] && r.colour[1] == r.colour[2]);
  CHECK(std::fabs(r.colour[0] - 128.0f / 255) < 1e-6f);
  s.colour = "red";
  r = cl::xray_read(s);
  CHECK(r.colour[0] == 1 && r.colour[1] == 1 && r.colour[2] == 1);
  s.colour = "400 -5 0";
  r = cl::xray_read(s);
  CHECK(r.colour[0] == 1 && r.colour[1] == 0);
  s.mode = 9;
  CHECK(cl::xray_read(s).mode == 3);
}
