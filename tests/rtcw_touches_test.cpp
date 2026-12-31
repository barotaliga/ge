// What flies in Return to Castle Wolfenstein told as small bodies, so a torch's flame bends as a
// rocket or a grenade goes through its air.
//
// ge:summary Tests Wolfenstein's shots and thrown pieces as bodies: place, matter, number, none
// ge:keywords test rtcw rtcw_thing_touches rtcw_piece_touches air_body flame grenade rocket gib
// ge:skill classic shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_touches.hpp"

#include <cmath>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/world/passing_flames.hpp"

namespace cl = shooters_edge::client;
using ge::water::Matter;

TEST(shots_and_items_are_bodies_and_scenery_and_light_are_not) {
  cl::RtcwSceneModel told;
  told.entity = 70;
  told.origin[0] = 40, told.origin[1] = -80, told.origin[2] = 120;
  std::vector<cl::FigureBox> out;
  cl::rtcw_thing_touches(told, false, 0.1, out);
  CHECK(out.empty());  // the map's scenery

  told.flies = true;
  cl::rtcw_thing_touches(told, false, 0.1, out);
  CHECK(out.size() == size_t{1});
  double at[3];
  ge::bsp::to_engine(told.origin, at);
  for (int k = 0; k < 3; ++k) CHECK(std::fabs((out[0].lo[k] + out[0].hi[k]) / 2 - at[k]) < 1e-4);
  CHECK(cl::air_body(out[0]).has_value());

  cl::rtcw_thing_touches(told, true, 0.1, out);  // a bolt of light
  CHECK(!cl::air_body(out[1]).has_value());

  told.flies = false, told.item = true;  // a pack thrown to a friend
  cl::rtcw_thing_touches(told, false, 0.1, out);
  CHECK(out.size() == size_t{3});
}

TEST(a_thing_is_as_thick_as_it_is_drawn_not_as_long) {
  CHECK(std::fabs(cl::rtcw_touch_radius({40, 8, 8}) - 4 * ge::bsp::kUnitM) < 1e-6);  // a rocket
}

TEST(a_thrown_piece_is_a_body_until_it_is_gone) {
  cl::RtcwHits::Piece limb;
  limb.number = 5, limb.until_ms = 1000;
  cl::RtcwHits::Piece splinter = limb;
  splinter.number = 6, splinter.model = 2;
  std::vector<cl::FigureBox> out;
  cl::rtcw_piece_touches(limb, 999, out);
  cl::rtcw_piece_touches(splinter, 999, out);
  CHECK(out.size() == size_t{2});
  CHECK(out[0].matter == Matter::flesh);
  CHECK(out[1].matter == Matter::metal);
  CHECK(out[0].entity != out[1].entity);
  CHECK(cl::air_body(out[0]).has_value() && cl::air_body(out[1]).has_value());
  cl::rtcw_piece_touches(limb, 1000, out);
  CHECK(out.size() == size_t{2});
}
