// What the tester of Return to Castle Wolfenstein's campaign (rtcw/server/rtcw_tester.hpp) does
// about the harder places of a level, each on a floor made for it: a gap to leap, a flooded shaft
// to dive and to rise through, a field that kills, a trigger on a ladder's way, a door whose switch
// is elsewhere, and somebody to be killed.
//
// ge:summary Tests: Return to Castle Wolfenstein's tester leaps, swims and gets round what kills
// ge:keywords rtcw tester pathfinding leap swim dive water trigger_hurt ladder switch door test
// ge:skill shooter bots testing
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "rtcw_tester_rig.hpp"

using namespace rtcw_test;

TEST(he_leaps_a_gap_with_a_run_before_it) {
  // 96 across, and too deep to be got out of.
  Course c(between_walls(700, -900, {{-100, 200, -64, 64, -32, 0}, {296, 700, -64, 64, -32, 0}}),
           {}, "");
  CHECK(c.gets_to({500, 0, 24}, WayGait::leap));
  CHECK(c.plays("stand 500 0 24", 20'000));
}

// A flooded shaft 200 deep, its water a hand under the floor he comes from; a sluice leads out of
// it under water on its far side, 60 down.
std::vector<Box> flooded() {
  return between_walls(700, -232,
                       {{-100, 200, -64, 64, -232, 0},
                        {200, 400, -64, 64, -232, -200},
                        {200, 700, -64, 64, -200, -8, gc::kRtcwWater},
                        {400, 700, -64, 64, -232, -80},
                        {400, 700, -64, 64, 8, 500}});
}
constexpr Vec3f kBottom{300, 0, -176}, kSluice{600, 0, -56};

TEST(he_dives_to_the_bottom_and_rises_to_a_sluice) {
  Course c(flooded(), {}, "");
  CHECK(c.plays("stand 300 0 -176", 20'000));
  CHECK(c.me().origin[2] < -130);
  CHECK(c.gets_to(kSluice, WayGait::swim));
  CHECK(c.plays("stand 600 0 -56", 20'000));
}

// A field that kills, across all of the passage or half of it.
std::string field(std::string_view keys) {
  return R"({ "classname" "trigger_hurt" "model" "*1" "dmg" "1000" "targetname" "field")" +
         std::string(keys) + "}";
}
constexpr std::string_view kStartsOff = R"( "spawnflags" "1")";

TEST(a_field_that_kills_is_a_wall_while_it_is_on) {
  const auto hall = between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}});
  const Vec3f past{500, 0, 24};
  constexpr std::array<Box, 1> kHalf = {{{200, 260, -64, 0, 0, 100}}};
  Course half(hall, kHalf, field(""));
  CHECK(half.plays("stand 500 0 24", 20'000) && half.health() == 100);
  constexpr std::array<Box, 1> kWhole = {{{200, 260, -64, 64, 0, 100}}};
  Course whole(hall, kWhole, field(""));
  CHECK(!whole.gets_to(past, WayGait::walk));
  Course off(hall, kWhole, field(kStartsOff));
  CHECK(off.gets_to(past, WayGait::walk));
}

TEST(a_goal_on_a_ladders_way_is_met) {
  constexpr Box kCliff{300, 700, -64, 64, 0, 300, gc::kRtcwSolid, gc::kRtcwSurfLadder};
  constexpr std::array<Box, 1> kHalfWay = {{{260, 300, -64, 64, 150, 170}}};
  Course c(between_walls(700, -32, {{-100, 300, -64, 64, -32, 0}, kCliff}), kHalfWay,
           R"({ "classname" "ai_trigger" "ainame" "player" "target" "half" "model" "*1"})");
  CHECK(c.plays("touch half", 20'000));
  CHECK(c.me().origin[2] > 80);
}

TEST(a_door_his_hand_does_not_open_has_its_switch_elsewhere) {
  // The door across the passage opens by its name alone, and a relay stands between it and the
  // button behind him.
  constexpr std::array<Box, 2> kMoving = {
      {{300, 312, -64, 64, 1, 120}, {-60, -52, 60, 64, 40, 48}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kMoving,
           R"({ "classname" "func_door" "model" "*1" "angle" "-1" "targetname" "gate" "wait" "-1"}
{ "classname" "target_relay" "targetname" "pressed" "target" "gate" "origin" "0 0 40"}
{ "classname" "func_button" "model" "*2" "target" "pressed" "wait" "-1"})");
  CHECK(c.plays("stand 500 0 24", 40'000));
}

TEST(a_door_behind_an_area_that_takes_the_press_is_opened) {
  // The hand meets what hangs a step before the door: he goes on till it meets the door.
  constexpr std::array<Box, 2> kMoving = {
      {{300, 312, -64, 64, 1, 120}, {262, 278, -64, 64, 0, 120}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kMoving,
           R"({ "classname" "func_door_rotating" "model" "*1" "wait" "-1"}
{ "classname" "trigger_aidoor" "model" "*2" "target" "nobody"})");
  CHECK(c.plays("stand 500 0 24", 40'000));
}

TEST(onto_a_crate_he_jumps) {
  constexpr Box kCrate{200, 260, 7, 64, 0, 48};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}, kCrate}), {}, "");
  CHECK(c.plays("stand 230 44 72", 20'000));
  CHECK(c.me().origin[2] > 70);
}

TEST(a_switch_that_will_not_work_again_counts_as_pressed) {
  constexpr std::array<Box, 1> kArea = {{{100, 120, 40, 64, 30, 60}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kArea,
           R"({ "classname" "target_relay" "targetname" "lamp" "origin" "0 0 40"}
{ "classname" "func_invisible_user" "model" "*1" "target" "lamp" "delay" "9999"})");
  CHECK(c.plays("work lamp", 20'000));
  CHECK(c.thing("lamp") != nullptr && c.thing("lamp")->state != sv::sb::SoloState::ready);
}

TEST(shut_in_he_slips_out_through_a_gap_he_only_just_fits) {
  // Four units wider than he is, with its middle between two rows of the way's places.
  constexpr Box kBelow{100, 130, -64, -14, 0, 200}, kAbove{100, 130, 26, 64, 0, 200};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}, kBelow, kAbove}), {}, "");
  CHECK(c.plays("stand 500 0 24", 20'000));
}

TEST(off_a_windows_sill_he_steps_out_over_a_deep_drop) {
  // The sill thinner than he is: his last place on it has only his edge on the wall.
  constexpr float kFar = -270;
  constexpr Box kSill{100, 116, -64, 64, kFar, 32};
  Course c(
      between_walls(700, kFar - 32,
                    {{-100, 100, -64, 64, kFar, 0}, kSill, {100, 700, -64, 64, kFar - 32, kFar}}),
      {}, "");
  c.stand({97, 0, 56.125f});  // at rest on the near side of it
  CHECK(c.plays("stand 500 0 -246", 6000));
}

TEST(a_way_out_ends_his_fall) {
  // A shaft too deep to live through, and the level's end across it on the way down.
  constexpr std::array<Box, 1> kOut = {{{200, 400, -64, 64, -300, -280}}};
  Course c(between_walls(700, -2032,
                         {{-100, 200, -64, 64, -2032, 0},
                          {200, 400, -64, 64, -2032, -2000},
                          {400, 700, -64, 64, -2032, 200}}),
           kOut, R"({ "classname" "ai_trigger" "ainame" "player" "target" "endmap" "model" "*1"})");
  CHECK(c.thing("endmap")->kind == sv::sb::SoloKind::exit);
  CHECK(c.gets_to({300, 0, -290}, WayGait::fall));
}

TEST(a_hatch_opens_to_a_hand_under_it_alone) {
  // Over a pit, its handle an unseen area on its underside.
  constexpr std::array<Box, 2> kMoving = {
      {{200, 300, -64, 64, -12, 0}, {200, 300, -64, 64, -20, -12}}};
  Course c(between_walls(700, -232,
                         {{-100, 200, -64, 64, -232, 0},
                          {200, 300, -64, 64, -232, -200},
                          {300, 700, -64, 64, -232, 0}}),
           kMoving, R"({ "classname" "func_door" "model" "*1" "angle" "0" "targetname" "hatch"}
{ "classname" "target_relay" "targetname" "crew" "target" "hatch" "origin" "0 0 40"}
{ "classname" "func_invisible_user" "model" "*2" "target" "hatch"})");
  const Vec3f pit{250, 0, -176};
  CHECK(!c.way(pit).found);
  c.stand({250, 0, -175.875f});
  c.tester.look(c.view);
  CHECK(c.view.way.zones.front().kind == sv::sb::WayZoneKind::open);
}

TEST(a_lift_at_the_end_of_its_path_is_at_rest) {
  constexpr std::array<Box, 1> kLift = {{{200, 300, -60, 60, 0, 8}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kLift,
           R"({ "classname" "script_mover" "model" "*1" "scriptname" "tram"})");
  const sv::sb::SoloThing* tram = c.thing("tram");
  CHECK(tram != nullptr && tram->state == sv::sb::SoloState::ready);
  gc::RtcwTrajectory& path = c.r().game.ents[size_t(tram->id)].s.pos;
  path = {gc::kRtcwTrLinearStop, c.r().game.level_time, 1000, {}, {0, 0, 10}};
  CHECK(c.thing("tram")->state == sv::sb::SoloState::going);
  path.time -= 2000;
  CHECK(c.thing("tram")->state == sv::sb::SoloState::ready);
}

TEST(what_is_shot_down_is_seen_from_where_it_shows) {
  // Its middle lies inside it: the line to it ends at its face.
  constexpr std::array<Box, 1> kCrate = {{{500, 560, -30, 30, 0, 60}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kCrate,
           R"({ "classname" "func_explosive" "model" "*1" "health" "10" "targetname" "crate"})");
  c.tester.look(c.view);
  const auto line =
      c.view.way.sweep(c.view.way.ctx, {0, 0, 64}, {530, 0, 30}, sv::sb::WayPose::point, false);
  CHECK(line.free());
}
