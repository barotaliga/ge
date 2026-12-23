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
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using Goal = sv::RtcwTesterGoal;
using sv::RtcwGait;
using sv::sh::Vec3f;

struct Box {
  float x0, x1, y0, y1, z0, z1;
  int32_t contents = gc::kRtcwSolid;
  int32_t flags = 0;
};

br::WorldBrush brush(const Box& b) {
  const float lo[3] = {b.x0, b.y0, b.z0}, hi[3] = {b.x1, b.y1, b.z1};
  br::WorldBrush made = br::box_brush(lo, hi, b.contents);
  for (br::WorldSide& side : made.sides) side.flags = b.flags;
  return made;
}

// The world of `still`, with the player at 0 0 24, a brush model for each of `moving` ("*1" the
// first) and the entities of `things`.
class Course {
 public:
  Course(std::span<const Box> still, std::span<const Box> moving, std::string_view things) {
    br::BrushWorld world;
    world.models.resize(1);
    for (const Box& b : still) world.models[0].push_back(brush(b));
    for (const Box& b : moving) world.models.push_back({brush(b)});
    std::string text = R"({"classname" "worldspawn"}
{"classname" "info_player_start" "origin" "0 0 24"})";
    text += things;
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    r->set.map_name = "course";
    CHECK_MSG(sv::rtcw_rules_start(*r, text, sv::rtcw_brush_collide(*tracer_), 1000, 5), r->fault);
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ\\cg_autoactivate\\1", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;
    r->game.clients[0].origin[2] = 24.125f;
    sv::rtcw_rules_frame(*r, now_ += 50);
  }

  bool gets_to(Vec3f to, RtcwGait by) {
    const Vec3f wide{8, 8, 8};
    const auto way = sv::rtcw_way_find(*r, ways, 0, to - wide, to + wide);
    return std::ranges::any_of(way, [&](const sv::RtcwWayPoint& p) { return p.gait == by; });
  }
  // Whether the plan is played through within `ms`.
  bool plays(std::span<const sv::RtcwTesterStep> plan, int32_t ms) {
    tester.plan = plan;
    for (const int32_t end = now_ + ms;
         now_ < end && tester.step < plan.size() && tester.fault.empty();) {
      sv::rtcw_rules_frame(*r, now_ += 50);
      sv::rtcw_tester_hears(*r, tester, 0);
      sv::rtcw_rules_move(*r, 0, sv::rtcw_tester_think(*r, tester, 0));
    }
    return tester.step == plan.size() && health() > 0;
  }
  int32_t health() const { return r->game.clients[0].stats[gc::kRtcwStatHealth]; }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwWays ways;
  sv::RtcwTester tester;

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

// Walls 128 apart along +x to `far`, from `low` up.
std::vector<Box> between_walls(float far, float low, std::initializer_list<Box> more) {
  std::vector<Box> all = {{-116, far, -80, -64, low, 500},
                          {-116, far, 64, 80, low, 500},
                          {-116, -100, -64, 64, low, 500},
                          {far, far + 16, -80, 80, low, 500}};
  all.insert(all.end(), more);
  return all;
}

}  // namespace

TEST(he_leaps_a_gap_with_a_run_before_it) {
  // 96 across, and too deep to be got out of.
  Course c(between_walls(700, -900, {{-100, 200, -64, 64, -32, 0}, {296, 700, -64, 64, -32, 0}}),
           {}, "");
  const Vec3f over{500, 0, 24};
  CHECK(c.gets_to(over, RtcwGait::kLeap));
  const std::array<sv::RtcwTesterStep, 1> plan = {{{Goal::kPlace, "over", over}}};
  CHECK(c.plays(plan, 20'000));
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
  const std::array<sv::RtcwTesterStep, 2> plan = {
      {{Goal::kPlace, "the bottom", kBottom}, {Goal::kPlace, "the sluice", kSluice}}};
  CHECK(c.plays(std::span(plan).first(1), 20'000));
  CHECK(c.r->game.clients[0].origin[2] < -130);
  CHECK(c.gets_to(kSluice, RtcwGait::kSwim));
  CHECK(c.plays(plan, 20'000));
}

// A field that kills, across all of the passage or half of it.
std::string field(std::string_view keys) {
  return R"({"classname" "trigger_hurt" "model" "*1" "dmg" "1000" "targetname" "field")" +
         std::string(keys) + "}";
}
constexpr std::string_view kStartsOff = R"( "spawnflags" "1")";

TEST(a_field_that_kills_is_a_wall_while_it_is_on) {
  const auto hall = between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}});
  const Vec3f past{500, 0, 24};
  const std::array<sv::RtcwTesterStep, 1> plan = {{{Goal::kPlace, "past it", past}}};
  constexpr std::array<Box, 1> kHalf = {{{200, 260, -64, 0, 0, 100}}};
  Course half(hall, kHalf, field(""));
  CHECK(half.plays(plan, 20'000) && half.health() == 100);
  constexpr std::array<Box, 1> kWhole = {{{200, 260, -64, 64, 0, 100}}};
  Course whole(hall, kWhole, field(""));
  CHECK(!whole.gets_to(past, RtcwGait::kWalk));
  Course off(hall, kWhole, field(kStartsOff));
  CHECK(off.gets_to(past, RtcwGait::kWalk));
}

TEST(a_goal_on_a_ladders_way_is_met) {
  constexpr Box kCliff{300, 700, -64, 64, 0, 300, gc::kRtcwSolid, gc::kRtcwSurfLadder};
  constexpr std::array<Box, 1> kHalfWay = {{{260, 300, -64, 64, 150, 170}}};
  Course c(between_walls(700, -32, {{-100, 300, -64, 64, -32, 0}, kCliff}), kHalfWay,
           R"({"classname" "ai_trigger" "ainame" "player" "target" "half" "model" "*1"})");
  constexpr std::array<sv::RtcwTesterStep, 1> kPlan = {{{Goal::kTrigger, "half", {}}}};
  CHECK(c.plays(kPlan, 20'000));
  CHECK(c.r->game.clients[0].origin[2] > 80);
}

TEST(a_door_his_hand_does_not_open_has_its_switch_elsewhere) {
  // The door across the passage opens by its name alone, and a relay stands between it and the
  // button behind him.
  constexpr std::array<Box, 2> kMoving = {
      {{300, 312, -64, 64, 1, 120}, {-60, -52, 60, 64, 40, 48}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kMoving,
           R"({"classname" "func_door" "model" "*1" "angle" "-1" "targetname" "gate" "wait" "-1"}
{"classname" "target_relay" "targetname" "pressed" "target" "gate" "origin" "0 0 40"}
{"classname" "func_button" "model" "*2" "target" "pressed" "wait" "-1"})");
  const std::array<sv::RtcwTesterStep, 1> plan = {{{Goal::kPlace, "past it", {500, 0, 24}}}};
  CHECK(c.plays(plan, 40'000));
  CHECK(c.tester.tried_at > 0);
}

TEST(onto_a_crate_he_jumps_where_his_middle_comes_down_on_it) {
  constexpr Box kCrate{200, 260, 7, 64, 0, 48};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}, kCrate}), {}, "");
  const Vec3f on{230, 44, 72}, wide{4, 4, 8};
  const auto way = sv::rtcw_way_find(*c.r, c.ways, 0, on - wide, on + wide);
  const auto up = std::ranges::find(way, RtcwGait::kJump, &sv::RtcwWayPoint::gait);
  CHECK(up != way.end());
  CHECK(up->at.x >= kCrate.x0 - 8 && up->at.x <= kCrate.x1 + 8 && up->at.y >= kCrate.y0 - 8);
  const std::array<sv::RtcwTesterStep, 1> plan = {{{Goal::kPlace, "on it", on}}};
  CHECK(c.plays(plan, 20'000));
}

TEST(a_switch_that_will_not_work_again_counts_as_pressed) {
  constexpr std::array<Box, 1> kArea = {{{100, 120, 40, 64, 30, 60}}};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}}), kArea,
           R"({"classname" "target_relay" "targetname" "lamp" "origin" "0 0 40"}
{"classname" "func_invisible_user" "model" "*1" "target" "lamp" "delay" "9999"})");
  const std::array<sv::RtcwTesterStep, 2> plan = {
      {{Goal::kUse, "lamp", {}}, {Goal::kUse, "lamp", {}}}};
  CHECK(c.plays(plan, 20'000));
}

TEST(shut_in_he_slips_out_through_a_gap_he_only_just_fits) {
  // Four units wider than he is, with its middle between two rows of the way's places.
  constexpr Box kBelow{100, 130, -64, -14, 0, 200}, kAbove{100, 130, 26, 64, 0, 200};
  Course c(between_walls(700, -32, {{-100, 700, -64, 64, -32, 0}, kBelow, kAbove}), {}, "");
  const std::array<sv::RtcwTesterStep, 1> plan = {{{Goal::kPlace, "out", {500, 0, 24}}}};
  CHECK(c.plays(plan, 20'000));
}

TEST(off_a_windows_sill_he_steps_out_over_a_deep_drop) {
  // The sill thinner than he is: his last place on it has only his edge on the wall.
  constexpr float kFar = -270;
  constexpr Box kSill{100, 116, -64, 64, kFar, 32};
  Course c(
      between_walls(700, kFar - 32,
                    {{-100, 100, -64, 64, kFar, 0}, kSill, {100, 700, -64, 64, kFar - 32, kFar}}),
      {}, "");
  const std::array<sv::RtcwTesterStep, 1> plan = {{{Goal::kPlace, "below", {500, 0, kFar + 24}}}};
  // At rest on the near side of it.
  c.r->game.clients[0].origin[0] = 97;
  c.r->game.clients[0].origin[2] = 56.125f;
  CHECK(c.plays(plan, 4500));  // with no time to stand there
}
