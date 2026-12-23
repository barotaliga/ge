// kits/brush/app/bsp_draw.hpp's budget for the shadow cubes a frame draws: every cube on the
// map's first frame that shadows anything (no cube held yet), however many frames a look that
// casts none drew before it; `fresh_cubes` a frame after that; `first_all` off keeps the budget
// from the first frame on (a window that warms the map up itself).
//
// ge:summary Tests for the shadow cubes' budget a frame (the load's first shadowed frame)
// ge:keywords test brush bsp shadow-cubes fresh_cubes first_all fresh_cube_budget warm-up
// ge:skill brush testing
#include <cmath>
#include <cstddef>

#include "brush/app/bsp_draw.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;

TEST(the_first_frame_that_shadows_draws_every_cube) {
  ba::Options o;
  o.fresh_cubes = 2;
  CHECK(ba::fresh_cube_budget(o, false, 48) == size_t(48));
}

TEST(a_frame_after_the_cubes_are_in_draws_the_budget) {
  ba::Options o;
  o.fresh_cubes = 2;
  CHECK(ba::fresh_cube_budget(o, true, 48) == size_t(2));
  o.fresh_cubes = -1;
  CHECK(ba::fresh_cube_budget(o, true, 48) == size_t(0));
}

TEST(a_window_that_warms_the_map_up_gets_the_budget_from_the_first_frame) {
  ba::Options o;
  o.fresh_cubes = 2;
  o.first_all = false;
  CHECK(ba::fresh_cube_budget(o, false, 48) == size_t(2));
}

TEST(a_device_with_fewer_cube_slots_draws_what_it_holds) {
  ba::Options o;
  CHECK(ba::fresh_cube_budget(o, false, 42) == size_t(42));
}

// What a hit throws is lit as the face it came off (bsp.wgsl's lit_face, worked by hand here).
TEST(a_thing_beside_a_face_is_lit_as_the_face) {
  ba::Options o;
  o.brightness = 1.25;
  const float grey[3] = {0.2140411f, 0.2140411f, 0.2140411f};  // half in the display's values
  const float half[3] = {0.5f, 0.5f, 0.5f}, one[3] = {1, 1, 1}, two[3] = {2, 2, 2};
  float out[3];
  ba::face_light(o, grey, half, out);  // multiplied as light is
  CHECK(std::fabs(out[0] - 0.625f) < 1e-4f);
  o.painted_light = true;
  ba::face_light(o, grey, one, out);  // a luxel of 128: the colour as painted
  CHECK(std::fabs(out[0] - 1.25f) < 1e-3f);
  ba::face_light(o, grey, half, out);  // a quarter of the display's white: 0.0509 linear
  CHECK(std::fabs(out[0] * grey[0] - 1.25f * 0.0508761f) < 1e-4f);
  ba::face_light(o, grey, two, out);  // its white
  CHECK(std::fabs(out[0] * grey[0] - 1.25f) < 1e-3f);
}

TEST(a_map_shown_at_its_brightest_colour_keeps_that_light_beside_it) {
  ba::Options o;
  o.brightness = 1;
  o.painted_light = o.software_brightest = true;
  const float grey[3] = {0.2140411f, 0.2140411f, 0.2140411f};
  const float red[3] = {1, 0.5f, 0.5f}, bright[3] = {4, 4, 4};
  float out[3];
  ba::face_light(o, grey, red, out);
  CHECK(out[0] > 1.5f && out[1] > 0.25f);  // raised, its hue kept
  CHECK(out[0] > 3 * out[1]);
  ba::face_light(o, grey, bright, out);  // never over the display's white
  CHECK(std::fabs(out[0] * grey[0] - 1) < 1e-3f);
}

}  // namespace
