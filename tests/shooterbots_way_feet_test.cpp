// FOUND WAYS PLAYED BY THE MOVE (kits/shooterbots/way_feet.hpp, way_play.hpp): the nav course's
// trips gone by a player's own commands through Quake's move, on clip hulls; and, in a body 72 high
// that ducks off the ground too, halls of boxes for the places a body only just fits.
//
// ge:summary Tests: found ways played to their goals by Quake's own move on the nav course and in
// ge:summary halls that only just fit
// ge:keywords test way feet way_play player_move leap hop stairs clip-hull narrow-gap
// ge:keywords flooded-opening low-ledge ladder-descend faces-rungs
// ge:skill shooterbots bots testing
#include <algorithm>
#include <string>

#include "check.hpp"
#include "shooter/body_boxes.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/way_feet.hpp"
#include "shooterbots/way_play.hpp"
#include "shooterbots/way_world.hpp"
#include "shooterbots_way_halls.hpp"
#include "shooters_edge/q1/defs/q1_move.hpp"
#include "shooters_edge/sim/nav_course.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace se = shooters_edge::sim;
using ge::tests::Hall;

namespace {

// 36 across and 72 high, 48 stooped, and he stoops in the air too.
constexpr sh::BodyBoxes kTall{"tall", 18, -24, 48, 24, -8, true, true, 0, 0.5f, false, 14};

sh::MoveSettings tall() {
  sh::MoveSettings set;
  ge::classic::q1_plays(set);
  set.body = &kTall;
  return set;
}

sb::WayPlayed plays(Hall& h, sh::Vec3f from, sh::Vec3f to, const std::string& what,
                    float health = 100) {
  sb::WaySearch search(h.memory);
  sb::WayPlaySettings how;
  how.limit_s = 20;
  how.asks = 1;
  how.health = health;
  how.trail = true;
  const sb::WayPlayed p = sb::way_play(search, h.way.level(), h.way.body, h.world, h.move, from,
                                       sb::way_to_spot(to, 12), how);
  CHECK_MSG(p.found, what + ": no way");
  CHECK_MSG(p.reached, what + ": not reached");
  return p;
}

}  // namespace

TEST(the_course_is_played_on_clip_hulls) {
  se::NavCourse map;
  se::build_nav_course(map);
  sh::MoveWorld world;
  sb::map_world(map.world.model(), world);
  sh::MoveSettings set;
  ge::classic::q1_plays(set);
  sb::WayWorld way;
  way.world = &world;
  way.body = sb::way_walker(set);
  sb::WayMemory memory(way.body);
  sb::WaySearch search(memory);
  const sh::Vec3f trips[][2] = {{map.platform, map.east_ledge},
                                {map.pit_floor, map.crate_top},
                                {map.east_floor, map.platform},
                                {map.crate_top, map.east_floor}};
  for (const auto& t : trips) {
    sb::WayPlaySettings how;
    how.limit_s = 20;
    how.asks = 2;
    const sb::WayPlayed p = sb::way_play(search, way.level(), way.body, world, set, t[0],
                                         sb::way_to_spot(t[1], 12), how);
    CHECK_MSG(p.reached, "from " + std::to_string(t[0].x) + ", " + std::to_string(t[0].y) + " to " +
                             std::to_string(t[1].x) + ", " + std::to_string(t[1].y) + ": " +
                             std::to_string(p.asked) + " ways asked for");
  }
}

TEST(a_gap_4_wider_than_he_is_is_found_wherever_its_wall_stands) {
  // Its middle, y = 0, lies between two columns; the wall's face at every place in a column.
  for (int face = 40; face < 56; face++) {
    Hall h(tall());
    const float x = static_cast<float>(face);
    h.room(-128, -128, 0, 256, 128, 256);
    h.solid(x, -128, 0, x + 48, -20, 256);
    h.solid(x, 20, 0, x + 48, 128, 256);
    h.build();
    plays(h, {-96, -64, 24}, {200, -64, 24}, "a wall at " + std::to_string(face));
  }
}

TEST(a_flooded_opening_is_swum_at_the_one_height_he_fits) {
  // Under the rim of the water: the opening's foot, its top, and how far it is cut to either side.
  const float openings[][3] = {{-80, 8, 64}, {-80, 0, 64}, {-90, -14, 64}, {-120, -36, 20}};
  for (const auto& o : openings) {
    Hall h(tall());
    h.room(-128, -128, -256, 288, 128, 128);
    h.solid(0, -128, -256, 32, 128, o[0]);
    h.solid(0, -128, o[1], 32, 128, 128);
    h.solid(0, -128, o[0], 32, -o[2], o[1]);
    h.solid(0, o[2], o[0], 32, 128, o[1]);
    h.water(-128, -128, -256, 288, 128, 0);
    h.build();
    plays(h, {-72, 40, -20}, {200, 40, -64},
          "from " + std::to_string(o[0]) + " to " + std::to_string(o[1]));
  }
}

TEST(a_ledge_with_no_room_to_stand_is_jumped_up_to_and_stooped_onto) {
  Hall h(tall());
  h.room(-256, -128, 0, 256, 128, 256);
  h.solid(0, -128, 0, 256, 128, 40);
  h.solid(0, -128, 96, 256, 128, 256);  // 56 over the ledge
  h.build();
  plays(h, {-160, 0, 24}, {160, 0, 64}, "onto the low ledge");
}

TEST(he_faces_the_rungs_before_he_lets_himself_down) {
  Hall h(tall());
  h.room(-256, -128, 0, 256, 128, 640);
  h.solid(64, -128, 0, 256, 128, 400);  // a cliff he does not survive falling off
  h.ladder(60, -24, 0, 64, 24, 400);
  h.build();
  const sb::WayPlayed p = plays(h, {160, 40, 424}, {-128, 40, 24}, "down the rungs", 4);
  // He never falls: the rungs let him down 200 a second.
  const float tick = 0.013f;
  float fastest = 0;
  for (size_t i = 1; i < p.trail.size(); i++)
    fastest = std::max(fastest, (p.trail[i - 1].z - p.trail[i].z) / tick);
  CHECK_MSG(fastest < 240, std::to_string(fastest) + " a second down");
  // Still on the floor over them he looks at them, and pushes the other way.
  size_t leg = 1;
  while (leg < p.first.steps.size() && p.first.steps[leg].gait != sb::WayGait::descend) leg++;
  CHECK(leg < p.first.steps.size());
  if (leg == p.first.steps.size()) return;
  sb::Way down;
  down.steps = {p.first.steps[leg - 1], p.first.steps[leg]};
  sb::WayFeet feet;
  feet.set(down, h.way.body);
  const sb::WayKeys keys = feet.step({down.steps[0].at, {}, true, false}, tick);
  CHECK(keys.yaw < 1 || keys.yaw > 359);  // the rungs lie toward +x, the edge toward -x
  CHECK(keys.ahead < 0);
}
