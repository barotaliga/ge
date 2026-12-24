// The box of pixels a picture shows of a triangle (screen_box.hpp).
//
// ge:summary A triangle's box on the screen: inside, outside, and running past the eye
// ge:keywords screen-box clip-space polygon-clip see-through layer
// ge:skill brush render
#include "brush/app/screen_box.hpp"

#include "check.hpp"

using ge::brush::app::ScreenBox;

namespace {

using Corners = std::array<double, 4>[3];

// A corner in clip space for an eye at the origin that looks along +z, a unit wide a unit away.
constexpr std::array<double, 4> corner(double x, double y, double z) { return {x, y, 0, z}; }

}  // namespace

TEST(a_triangle_in_the_picture_covers_its_corners) {
  const Corners c = {corner(-1, -1, 2), corner(1, -1, 2), corner(1, 1, 2)};
  ScreenBox box;
  CHECK(box.empty());
  box.add(c, 200, 100);
  CHECK(box.lo[0] == 50.0);
  CHECK(box.hi[0] == 150.0);
  CHECK(box.lo[1] == 25.0);
  CHECK(box.hi[1] == 75.0);
}

TEST(a_triangle_off_the_picture_or_behind_the_eye_covers_nothing) {
  const Corners beside = {corner(5, -1, 2), corner(6, -1, 2), corner(6, 1, 2)};
  const Corners behind = {corner(-1, -1, -2), corner(1, -1, -2), corner(1, 1, -2)};
  ScreenBox box;
  box.add(beside, 200, 100);
  box.add(behind, 200, 100);
  CHECK(box.empty());
}

// A wall beside the eye that runs on behind it shows on its own side of the picture only.
TEST(a_wall_that_runs_past_the_eye_covers_only_its_side) {
  const Corners c = {corner(1, -1, 4), corner(1, 1, 4), corner(1, 0, -4)};
  ScreenBox box;
  box.add(c, 200, 100);
  CHECK(!box.empty());
  CHECK(box.lo[0] >= 124.9 && box.lo[0] <= 125.1);
  CHECK(box.hi[0] >= 199.9 && box.hi[0] <= 200.1);
  CHECK(box.lo[1] > 0.0);
  CHECK(box.hi[1] < 100.0);
}
