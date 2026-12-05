// Tests: a hard landing's dip (games/shooters_edge/classic/land_dip.hpp): the shape, and the
// held weapon's share.
//
// ge:summary Test: a hard landing's dip of the eye and the held weapon
// ge:keywords test land_dip landing-dip held_land_dip
// ge:skill classic shooter testing
#include <cmath>

#include "check.hpp"
#include "shooters_edge/classic/land_dip.hpp"

namespace gc = ge::classic;

namespace {
bool near(float a, float b) { return std::abs(a - b) < 1e-5f; }
}  // namespace

TEST(a_landing_sinks_evenly_then_comes_back_evenly) {
  const gc::LandDip shape{150, 300, 0.25f};
  CHECK(gc::land_dip(shape, -16, -20) == 0 && gc::land_dip(shape, -16, 0) == 0);
  CHECK(near(gc::land_dip(shape, -16, 75), -8));
  CHECK(near(gc::land_dip(shape, -16, 150), -16));
  CHECK(near(gc::land_dip(shape, -16, 300), -8));
  CHECK(gc::land_dip(shape, -16, 450) == 0 && gc::land_dip(shape, -16, 2000) == 0);
}

TEST(a_dip_with_no_sink_is_deepest_at_once) {
  const gc::LandDip shape{0, 200, 0};
  CHECK(near(gc::land_dip(shape, -10, 0), -10));
  CHECK(near(gc::land_dip(shape, -10, 100), -5));
  CHECK(gc::land_dip(shape, -10, 200) == 0);
}

TEST(the_held_weapon_adds_its_share) {
  const gc::LandDip shape{150, 300, 0.25f};
  CHECK(near(gc::held_land_dip(shape, -24, 150), -6));
  CHECK(gc::held_land_dip(gc::LandDip{150, 300, 0}, -24, 150) == 0);
}
