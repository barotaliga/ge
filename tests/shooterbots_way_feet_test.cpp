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
#include "shooters_edge/games/q1/defs/q1_move.hpp"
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

TEST(a_short_hop_goes_over_a_gap_onto_a_higher_ledge) {
  for (const float wide : {16.f, 24.f, 32.f, 44.f, 56.f})
    for (const float edge : {0.f, 5.f, 11.f}) {
      Hall h(tall());
      h.room(-256, -64, -768, 384, 64, 256);
      h.solid(-256, -64, -768, edge, 64, 0);
      h.solid(edge + wide, -64, -768, 384, 64, 40);
      h.build();
      const sb::WayPlayed p =
          plays(h, {-120, 0, 24}, {240, 0, 64},
                "a gap " + std::to_string(wide) + " wide at " + std::to_string(edge));
      CHECK(p.hurt == 0);
    }
}

TEST(a_ladder_is_left_onto_a_floor_whose_edge_lies_further_on) {
  for (const float back : {8.f, 30.f, 41.f, 48.f}) {  // the edge behind the rungs' face
    Hall h(tall());
    h.room(-256, -128, 0, 256, 128, 512);
    h.ladder(60, -24, 0, 64, 24, 300);
    h.solid(60 + back, -128, 0, 256, 128, 300);
    h.build();
    plays(h, {-128, 40, 24}, {200, -60, 324}, "an edge " + std::to_string(back) + " back");
  }
}

TEST(off_a_ladder_whose_floor_is_no_landing_at_its_very_edge) {
  Hall h(tall());
  h.room(-256, -128, 0, 256, 128, 512);
  h.ladder(60, -24, 0, 64, 24, 300);
  h.solid(68, -128, 0, 256, 128, 300);
  h.build();
  // The first of the floor counts as too slick to come down on, as where its edge is worn round.
  sb::WayLevel level = h.way.level();
  static auto* const plain = level.sweep;
  level.sweep = [](const void* ctx, sh::Vec3f from, sh::Vec3f to, sb::WayPose pose, bool open) {
    sb::WayTouch t = plain(ctx, from, to, pose, open);
    if (!t.free() && t.normal.z > 0.7f && t.at.z > 300 && t.at.x < 72) t.slick = true;
    return t;
  };
  sb::WaySearch search(h.memory);
  CHECK(search.find(level, {-128, 40, 24}, sb::way_to_spot({200, -60, 324})).found);
}

TEST(a_ladder_that_leans_back_is_climbed_along_its_face_and_gone_down) {
  for (const float back : {0.05f, 0.176f, 0.36f})  // 87, 80 and 70 degrees steep
    for (const float high : {142.f, 400.f}) {
      Hall h(tall());
      h.room(-256, -128, 0, 384, 128, high + 81);
      h.leaning_ladder(60, -128, 0, 384, 128, high, back);
      const float edge = 60 + back * high;
      h.solid(edge + 42, -128, high + 56, 384, 128, high + 81);  // a duct he stoops in
      h.build();
      const std::string what = std::to_string(back) + " back, " + std::to_string(high) + " high";
      plays(h, {-128, 40, 24}, {edge + 100, 0, high + 24}, "up " + what);
      plays(h, {edge + 20, 0, high + 24}, {-128, 40, 24}, "down " + what, 4);
    }
}

TEST(a_notch_whose_floor_is_a_strip_between_steep_sides_is_gone_through_on_the_strip) {
  for (const float off : {-6.f, -4.f, -2.f, 2.f, 4.f, 6.f}) {  // its middle, off a column's
    const float y = 6 + off;  // and there is 6 of play for him between the sides' feet
    Hall h(tall());
    h.room(-160, -160, 0, 240, 160, 192);
    h.solid(0, -160, 0, 50, 160, 12);
    h.bank(0, -160, 12, 50, y - 21 - 142, 192, y - 21);
    h.bank(0, 160, 12, 50, y + 21 + 142, 192, y + 21);
    h.build();
    plays(h, {-120, 60, 24}, {200, 60, 24}, "a notch " + std::to_string(off) + " off");
  }
}

TEST(wide_deep_water_with_the_goal_shut_off_is_felt_out_along_its_top_and_floor) {
  Hall h(tall());
  h.room(-1024, -1024, -1024, 1024, 1024, 128);
  h.solid(-1024, -1024, -1024, -896, 1024, -700);  // a shelf on the floor
  h.water(-1024, -1024, -1024, 1024, 1024, 0);
  // Out of a side wall's middle a tunnel leads to a chamber; the box in the corner is shut.
  h.solid(512, -1024, -1024, 1024, 1024, -560);
  h.solid(512, -1024, -440, 1024, 1024, 128);
  h.solid(512, -1024, -560, 1024, -64, -440);
  h.solid(512, 64, -560, 1024, 1024, -440);
  h.build();
  sb::WaySearch search(h.memory);
  const sb::Way in =
      search.find(h.way.level(), {-800, 0, -14}, sb::way_to_spot({700, 0, -500}, 16, 40));
  CHECK(in.found);
  CHECK(!search.find(h.way.level(), {-800, 0, -14}, sb::way_to_spot({900, 900, 60})).found);
  // A fifth of what every height of every column would be: what is left stands beside the walls.
  CHECK_MSG(h.memory.known() < 80000, std::to_string(h.memory.known()) + " places");
}

TEST(a_leap_may_be_faster_than_his_run_and_he_stops_at_the_edge_before_its_run_up) {
  // 180 across: more than he clears at his run.
  for (const float leap : {0.f, 320.f}) {
    Hall h(tall());
    h.room(-384, -128, -768, 640, 128, 256);
    h.solid(-384, -128, -768, 0, 128, 0);
    h.solid(180, -128, -768, 640, 128, 0);
    h.build();
    h.way.body.run = 200;
    h.way.body.leap = leap;
    h.memory = sb::WayMemory(h.way.body);
    if (leap == 0) {
      sb::WaySearch search(h.memory);
      CHECK(!search.find(h.way.level(), {-300, 0, 24}, sb::way_to_spot({500, 0, 24})).found);
      continue;
    }
    const sb::WayPlayed p = plays(h, {-300, 0, 24}, {500, 0, 24}, "a leap at a sprint");
    float lowest = 24;
    for (const sh::Vec3f& at : p.trail) lowest = std::min(lowest, at.z);
    CHECK_MSG(lowest > 0, "down to " + std::to_string(lowest));
    CHECK(std::any_of(p.first.steps.begin(), p.first.steps.end(), [](const sb::WayPace& s) {
      return s.gait == sb::WayGait::leap && s.speed > 200;
    }));
  }
}

TEST(a_place_flown_over_off_a_bump_is_behind_him) {
  sb::Way way;
  for (int i = 0; i < 4; i++) {
    sb::WayPace s;
    s.at = {static_cast<float>(i) * 16, 0, 24};
    s.gait = i == 0 ? sb::WayGait::start : sb::WayGait::walk;
    way.steps.push_back(s);
  }
  const sb::WayWalker body;
  sb::WayFeet feet;
  feet.set(way, body);
  feet.step({{16, 0, 54}, {300, 0, 0}, false, false}, 0.013f);
  CHECK(feet.next() == 2);
  feet.set(way, body);
  feet.step({{16, 0, 80}, {300, 0, 0}, false, false}, 0.013f);
  CHECK(feet.next() == 1);  // that high he has only passed over it
  // To and fro past a place he never gets hold of: lost in a few seconds.
  feet.set(way, body);
  int ticks = 0;
  for (; ticks < 1000 && !feet.lost(); ticks++)
    feet.step({{16, (ticks / 40) % 2 == 0 ? 30.f : -30.f, 24}, {}, true, false}, 0.013f);
  CHECK(feet.lost() && ticks < 400);
}
