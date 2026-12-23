// The tester of Return to Castle Wolfenstein's campaign (rtcw/server/rtcw_tester.hpp) and his ways
// (rtcw_tester_way.hpp), on a passage that holds one of everything a level puts in the way: a step,
// a ledge to jump up, a drop, a beam to duck under, a door, boards to break and a ladder.
//
// ge:summary Tests: Return to Castle Wolfenstein's tester finds his way and plays a level through
// ge:keywords rtcw tester playthrough pathfinding ladder crouch jump door breakable test
// ge:skill shooter bots testing
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using sv::sh::Vec3f;

struct Box {
  float x0, x1, z0, z1;
  int32_t flags = 0;
};
// The passage along +x, 128 wide between walls.
constexpr std::array<Box, 6> kPassage = {{
    {-100, 1300, -32, 0},                       // the floor
    {200, 300, 0, 16},                          // a step
    {300, 400, 0, 52},                          // a ledge a jump up, and a drop behind it
    {500, 540, 52, 500},                        // a beam
    {1000, 1300, 0, 240, gc::kRtcwSurfLadder},  // a cliff with a ladder up its face
    {1290, 1300, 240, 500},                     // the end
}};
constexpr Vec3f kTop{1150, 0, 264};

br::WorldBrush brush(const Box& b, float y0 = -64, float y1 = 64) {
  const float lo[3] = {b.x0, y0, b.z0}, hi[3] = {b.x1, y1, b.z1};
  br::WorldBrush made = br::box_brush(lo, hi);
  for (br::WorldSide& side : made.sides) side.flags = b.flags;
  return made;
}

constexpr std::string_view kStays = R"( "wait" "-1")";  // the door, once open

class Passage {
 public:
  explicit Passage(std::string_view door_keys = kStays, std::string_view more = "",
                   std::string_view boards = "5", bool flooded = false) {
    br::BrushWorld world;
    world.models.resize(1);
    for (const Box& b : kPassage) world.models[0].push_back(brush(b));
    const Box whole{-100, 1300, -32, 500};
    world.models[0].push_back(brush(whole, -80, -64));
    world.models[0].push_back(brush(whole, 64, 80));
    world.models[0].push_back(brush({-116, -100, -32, 500}));
    if (flooded) world.models[0].push_back(brush({400, 500, 0, 90}));
    if (flooded) world.models[0].back().contents = gc::kRtcwWater;
    world.models.push_back({brush({700, 712, 1, 120})});
    world.models.push_back({brush({800, 808, 1, 499})});
    world.models.push_back({brush({640, 648, 40, 48}, 60, 64)});  // a button on the wall
    world.models.push_back({brush({516, 520, 1, 51})});           // a grate under the beam
    world.models.push_back({brush({100, 130, 0.5f, 2}, -8, 8)});  // a plate on the floor
    world.models.push_back({brush({110, 130, 1, 100})});          // where a blade swings
    world.models.push_back({brush({410, 470, 30, 50})});          // under the ledge
    world.models.push_back({brush({560, 600, 1, 60}, 30, 64)});   // an area by the wall
    // Two blocks at his back, with just room for him between them.
    world.models.push_back({brush({-100, -26, 1, 200}, -64, -12.6f)});
    world.models.push_back({brush({-100, -26, 1, 200}, 24.4f, 64)});
    std::string text = R"({"classname" "worldspawn"}
{"classname" "info_player_start" "origin" "0 0 24"}
{"classname" "func_explosive" "model" "*2" "spawnflags" "4" "type" "wood" "health" ")";
    text += std::string(boards) + R"("}
{"classname" "ai_trigger" "ainame" "player" "target" "reached" "origin" "1150 0 264"}
{"classname" "func_door" "model" "*1" "angle" "-1")";
    text += std::string(door_keys) + "}" + std::string(more);
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    r->set.map_name = "passage";
    CHECK_MSG(sv::rtcw_rules_start(*r, text, sv::rtcw_brush_collide(*tracer_), 1000, 5), r->fault);
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ\\cg_autoactivate\\1", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;
    r->game.clients[0].origin[2] = 24.125f;
    sv::rtcw_rules_frame(*r, now_ += 50);
  }
  std::vector<sv::RtcwWayPoint> way(Vec3f to) {
    const Vec3f wide{8, 8, 8};
    return sv::rtcw_way_find(*r, ways, 0, to - wide, to + wide);
  }
  // Played by `t` for at most `ms`, till its plan is through or it finds a fault.
  void play(sv::RtcwTester& t, int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end && t.step < t.plan.size() && t.fault.empty();) {
      sv::rtcw_rules_frame(*r, now_ += 50);
      sv::rtcw_tester_hears(*r, t, 0);
      sv::rtcw_rules_move(*r, 0, sv::rtcw_tester_think(*r, t, 0));
    }
  }

  // The player at `at`.
  void stand(Vec3f at) {
    for (int i = 0; i < 3; ++i) r->game.clients[0].origin[i] = at[i];
    r->game.ents[0].r.origin = at;
    ge::gen3::space_link(r->space, r->game.ents[0]);
  }
  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
  }
  // One of the enemy in client slot `slot`, standing at `at` with `health`.
  void station(int32_t slot, Vec3f at, int32_t health) {
    gc::RtcwPlayerState& ps = r->game.clients[size_t(slot)];
    ps.stats[gc::kRtcwStatHealth] = health;
    for (int i = 0; i < 3; ++i) ps.origin[i] = at[i];
    sv::RtcwEnt& body = r->game.ents[size_t(slot)];
    body.s.number = slot;
    body.r.contents = gc::kRtcwBody;
    body.r.mins = {-18, -18, -24};
    body.r.maxs = {18, 18, 48};
    body.r.origin = at;
    ge::gen3::space_link(r->space, body);
    sv::RtcwCampaignCast cast;
    cast.slot = slot;
    r->campaign.cast_in[size_t(slot)] = int32_t(r->campaign.casts.size());
    r->campaign.casts.push_back(cast);
  }
  // A dead body at `at`, in client slot `slot`.
  void lay_dead(int32_t slot, Vec3f at) {
    gc::RtcwPlayerState& ps = r->game.clients[size_t(slot)];
    ps.stats[gc::kRtcwStatHealth] = -5;
    for (int i = 0; i < 3; ++i) ps.origin[i] = at[i];
    sv::RtcwEnt& body = r->game.ents[size_t(slot)];
    body.s.number = slot;
    body.s.type = gc::kRtcwTypePlayer;
    body.r.contents = gc::kRtcwCorpse;
    body.r.mins = {-18, -18, -24};
    body.r.maxs = {18, 18, -8};
    body.r.origin = at;
    ge::gen3::space_link(r->space, body);
  }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwWays ways;

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

bool goes(const std::vector<sv::RtcwWayPoint>& way, sv::RtcwGait gait) {
  return std::ranges::any_of(way, [&](const sv::RtcwWayPoint& p) { return p.gait == gait; });
}

constexpr std::array<sv::RtcwTesterStep, 1> kUp = {{{sv::RtcwTesterGoal::kPlace, "up", kTop}}};

}  // namespace

TEST(his_way_has_every_gait_the_passage_asks_for) {
  Passage p;
  const auto way = p.way(kTop);
  CHECK(!way.empty());
  for (const sv::RtcwGait gait : {sv::RtcwGait::kWalk, sv::RtcwGait::kJump, sv::RtcwGait::kFall,
                                  sv::RtcwGait::kCrouch, sv::RtcwGait::kClimb})
    CHECK(goes(way, gait));
  CHECK(way.front().at.x == 0 && way.back().at.z > 200);
  // The level is felt out once: the same way asked for again looks at his own place alone.
  const int32_t felt = p.ways.felt;
  CHECK(p.way(kTop).size() == way.size() && p.ways.felt == felt + 1);
}

// On an edge his own cell's middle may be over the drop: that is no gap to leap.
TEST(a_way_begins_at_the_very_edge) {
  Passage p;
  for (int32_t x = 401; x < 418; ++x) {
    p.stand({float(x), 0, 76.125f});
    CHECK(!p.way({460, 0, 24}).empty());
  }
}

TEST(a_grate_he_meets_crouched_is_broken) {
  Passage p(
      kStays,
      R"({"classname" "func_explosive" "model" "*4" "spawnflags" "4" "type" "wood" "health" "5"})");
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 60'000);
  CHECK(t.step == 1);
}

TEST(a_bar_that_holds_a_door_locked_is_shot) {
  Passage p(
      R"( "wait" "-1" "key" "-1" "targetname" "gate")",
      R"({"classname" "target_lock" "targetname" "loose" "target" "gate" "key" "0" "origin" "600 0 100"}
{"classname" "func_explosive" "model" "*3" "spawnflags" "4" "type" "wood" "health" "5" "target" "loose"})");
  CHECK(p.way(kTop).empty());
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 60'000);
  CHECK(t.step == 1);
}

TEST(one_his_fire_does_nothing_to_is_let_be) {
  Passage p;
  p.station(1, {100, 0, 24}, 1'000'000);
  CHECK(sv::rtcw_tester_foe(*p.r, 0, -1).slot == 1 &&
        sv::rtcw_tester_foe(*p.r, 0, -1, sv::RtcwTesterManner::kLoud, -1, 1).slot < 0);
}

TEST(he_hunts_till_the_levels_script_is_content) {
  constexpr std::array<sv::RtcwTesterStep, 1> kAll = {
      {{sv::RtcwTesterGoal::kHunt, "all of them", {}, 2}}};
  Passage p;
  sv::RtcwTester t;
  t.plan = kAll;
  p.play(t, 1000);
  CHECK(t.step == 0);
  p.station(1, {400, 0, 24}, 20);
  p.play(t, 1000);
  CHECK(t.hunted == 1 || t.enemy == 1);
  p.r->campaign.mission.met = 2;
  p.play(t, 1000);
  CHECK(t.step == 1);
}

TEST(a_door_nobody_opens_ends_the_way) {
  Passage p(R"( "key" "-1")");
  CHECK(p.way({600, 0, 24}).size() > 10);
  CHECK(p.way(kTop).empty());
}

TEST(out_of_a_gap_as_wide_as_himself_he_goes_along_it) {
  Passage p(kStays, R"({"classname" "func_static" "model" "*9"}
{"classname" "func_static" "model" "*10"})");
  p.stand({-70, 5.9f, 24.125f});
  const auto way = p.way({100, 0, 24});
  CHECK(way.size() > 8);
  // Straight on until he is clear of them.
  for (const sv::RtcwWayPoint& at : way) CHECK(at.at.x > -8 || at.at.y == 5.9f);
  p.stand({-70, 5.9f, 24.125f});
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 3000);
  CHECK(p.r->game.clients[0].origin[0] > 60);
}

TEST(boards_no_gun_breaks_end_the_way) {
  Passage p(kStays, "", "0");
  CHECK(p.way({740, 0, 24}).size() > 10);
  CHECK(p.way(kTop).empty());
}

TEST(shut_off_he_tries_the_switch_he_can_get_to) {
  Passage p(R"( "wait" "-1" "targetname" "gate")",
            R"({"classname" "func_button" "model" "*3" "target" "gate" "wait" "-1"})");
  CHECK(p.way(kTop).empty());
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 60'000);
  CHECK(t.tried_at > 0 && t.step == 1);
}

TEST(a_door_comes_down_through_the_dead) {
  Passage p(R"( "wait" "1")");
  const int32_t door = p.r->door_parts.parts.at(0).entity;
  const std::array<float, 3> by = {600, 0, 24};
  CHECK(sv::rtcw_door_use(p.r->door_parts, p.r->game.ents.data(), door, by.data(), 0,
                          sv::RtcwDoorManner::kPlain,
                          p.r->game.level_time) == sv::RtcwDoorUse::kOpens);
  p.pass(800);
  CHECK(p.r->door_parts.parts[0].state == sv::RtcwDoorState::kOpen);
  p.lay_dead(1, {706, 0, 24});
  p.pass(6000);
  CHECK(p.r->door_parts.parts[0].state == sv::RtcwDoorState::kShut);
}

TEST(he_plays_the_passage_to_its_end) {
  Passage p;
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 60'000);
  CHECK(t.fault.empty() && t.step == 1 && t.step_ms.size() == 1);
  CHECK(t.shots > 0 && p.r->door_parts.opened == 1);
}

TEST(a_plan_the_level_does_not_hold_is_a_fault) {
  Passage p;
  constexpr std::array<sv::RtcwTesterStep, 1> kNowhere = {
      {{sv::RtcwTesterGoal::kTrigger, "nowhere", {}}}};
  sv::RtcwTester t;
  t.plan = kNowhere;
  p.play(t, 1000);
  CHECK(t.fault.find("nowhere") != std::string::npos);
  CHECK(sv::rtcw_tester_plan("escape1").size() == 16 && sv::rtcw_tester_plan("hall").empty());
}

TEST(he_gives_up_on_what_he_sees_but_cannot_reach) {
  Passage p(kStays, R"({"classname" "item_health_large" "origin" "150 0 180" "spawnflags" "1"})");
  p.r->game.clients[0].stats[gc::kRtcwStatHealth] = 50;
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 60'000);
  CHECK(t.given_up.size() == 1 && t.step == 1);
}

TEST(the_gun_is_the_one_for_the_distance) {
  gc::RtcwPlayerState ps;
  const auto takes = [&](int32_t gun, int32_t rounds) {
    ps.weapons[gun / 32] |= 1 << (gun % 32);
    ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))] = rounds;
  };
  CHECK(sv::rtcw_tester_gun(ps, 100) == gc::kRtcwWeaponKnife);
  takes(gc::kRtcwWeaponMp40, 32);
  CHECK(sv::rtcw_tester_gun(ps, 1500) == gc::kRtcwWeaponMp40);
  takes(gc::kRtcwWeaponFg42scope, 20);
  CHECK(sv::rtcw_tester_gun(ps, 100) == gc::kRtcwWeaponMp40);
  CHECK(sv::rtcw_tester_gun(ps, 1500) == gc::kRtcwWeaponFg42scope);
  CHECK(sv::rtcw_tester_gun(ps, 1500, sv::RtcwTesterManner::kLoud, 0, false) ==
        gc::kRtcwWeaponMp40);  // on his way
  // Between the two he keeps the one in his hands.
  CHECK(sv::rtcw_tester_gun(ps, 400) == gc::kRtcwWeaponMp40);
  ps.weapon = gc::kRtcwWeaponFg42scope;
  CHECK(sv::rtcw_tester_gun(ps, 400) == gc::kRtcwWeaponFg42scope);
  // What takes many rounds gets the gun that has them.
  takes(gc::kRtcwWeaponVenom, 200);
  CHECK(sv::rtcw_tester_gun(ps, 100) == gc::kRtcwWeaponMp40);
  CHECK(sv::rtcw_tester_gun(ps, 100, sv::RtcwTesterManner::kLoud, 180) == gc::kRtcwWeaponVenom);
}

TEST(cover_is_the_nearest_place_nobody_sees) {
  Passage p;
  // Seen from high over the start, he goes down behind the ledge.
  p.stand({350, 0, 76.125f});
  p.r->game.clients[0].stats[gc::kRtcwStatHealth] = 100;  // the drop is no matter to him
  const std::array<Vec3f, 1> eyes = {{{100, 0, 110}}};
  const auto way = sv::rtcw_way_cover(*p.r, p.ways, 0, eyes, 500);
  CHECK(!way.empty());
  if (!way.empty()) CHECK(way.back().at.x > 400 && way.back().at.z < 30);
  CHECK(sv::rtcw_way_cover(*p.r, p.ways, 0, eyes, 20).empty());
}

TEST(he_steps_aside_from_a_rocket) {
  Passage p;
  CHECK(sv::sh::length(sv::rtcw_tester_dodges(*p.r, 0)) == 0);
  constexpr gc::RtcwCharge kRocket{.name = "rocket", .thrown = false};
  constexpr int32_t kIt = 200;
  sv::RtcwMissileInAir& rocket = p.r->missiles.emplace_back();
  rocket.entity = kIt;
  rocket.charge = &kRocket;
  rocket.shooter = 1;
  sv::RtcwEnt& it = p.r->game.ents[kIt];
  it.r.origin = {500, 10, 24};
  it.s.pos.delta[0] = -900;
  const Vec3f away = sv::rtcw_tester_dodges(*p.r, 0);
  CHECK(away.y < -0.9f);  // it passes on his other side
  it.s.pos.delta[0] = 900;
  CHECK(sv::sh::length(sv::rtcw_tester_dodges(*p.r, 0)) == 0);
}

TEST(he_drops_from_a_brink_where_the_plan_says) {
  Passage p(kStays, R"({"classname" "ai_trigger" "ainame" "player" "target" "below"
"model" "*7"})");
  p.stand({360, 0, 76.125f});
  constexpr std::array<sv::RtcwTesterStep, 1> kDown = {
      {{sv::RtcwTesterGoal::kDrop, "below", {440, 0, 0}}}};
  sv::RtcwTester t;
  t.plan = kDown;
  p.play(t, 6000);
  const float x = p.r->game.clients[0].origin[0];
  CHECK(t.fault.empty() && t.step == 1 && x > 400 && x < 460);
}

TEST(he_walks_round_what_a_step_sets_off) {
  Passage p(kStays, R"({"classname" "func_button" "model" "*5" "angle" "-2" "wait" "-1"
"spawnflags" "8"})");
  constexpr Vec3f kPast{180, 0, 24};
  const auto way = p.way(kPast);
  CHECK(!way.empty() && goes(way, sv::RtcwGait::kWalk));
  for (const sv::RtcwWayPoint& at : way)
    CHECK(at.at.x < 78 || at.at.x > 152 || at.at.y < -30 || at.at.y > 30);
  constexpr std::array<sv::RtcwTesterStep, 1> kOn = {
      {{sv::RtcwTesterGoal::kPlace, "past it", kPast}}};
  sv::RtcwTester t;
  t.plan = kOn;
  p.play(t, 10'000);
  CHECK(t.step == 1);
  for (const sv::RtcwDoorPart& part : p.r->door_parts.parts)
    CHECK(part.state == sv::RtcwDoorState::kShut);
}

TEST(before_what_hurts_he_waits_till_it_is_still) {
  Passage p(kStays, R"({"classname" "trigger_hurt" "model" "*6" "targetname" "blade" "dmg" "40"
"spawnflags" "2"})");
  constexpr std::array<sv::RtcwTesterStep, 1> kOn = {
      {{sv::RtcwTesterGoal::kPlace, "past it", {180, 0, 24}}}};
  const gc::RtcwPlayerState& ps = p.r->game.clients[0];
  const int32_t whole = ps.stats[gc::kRtcwStatHealth];
  sv::RtcwTester t;
  t.plan = kOn;
  p.play(t, 4000);
  CHECK(t.step == 0 && ps.origin[0] < 90 && t.held_since > 0);
  for (const sv::RtcwSwitch& s : p.r->switches.all) sv::rtcw_use_entity(*p.r, s.entity, 0);
  p.play(t, 5000);
  CHECK(t.step == 1 && ps.stats[gc::kRtcwStatHealth] == whole);
}

TEST(he_goes_down_a_ladder_from_its_top) {
  Passage p;
  p.stand(kTop + Vec3f{0, 0, 0.125f});
  const auto way = p.way({940, 0, 24});
  CHECK(goes(way, sv::RtcwGait::kDescend) && !goes(way, sv::RtcwGait::kFall));
  constexpr std::array<sv::RtcwTesterStep, 1> kDown = {
      {{sv::RtcwTesterGoal::kPlace, "down", {940, 0, 24}}}};
  p.r->game.clients[0].stats[gc::kRtcwStatHealth] = 100;
  sv::RtcwTester t;
  t.plan = kDown;
  p.play(t, 20'000);
  CHECK(t.step == 1 && p.r->game.clients[0].stats[gc::kRtcwStatHealth] == 100);
}

TEST(water_over_his_head_is_swum) {
  Passage dry, wet(kStays, "", "5", true);
  const auto over = wet.way({450, 0, 76});
  CHECK(goes(over, sv::RtcwGait::kSwim) && over.back().at.z > 70);  // afloat
  CHECK(!dry.way({450, 0, 24}).empty() && !goes(dry.way({450, 0, 24}), sv::RtcwGait::kSwim));
  CHECK(goes(wet.way({450, 0, 24}), sv::RtcwGait::kSwim));  // he dives for what lies there
}

TEST(a_side_step_is_taken_over_floor_alone) {
  Passage p;
  p.stand({1022, 0, 264.125f});  // at the edge of the cliff
  CHECK(sv::rtcw_tester_room(*p.r, 0, {-1, 0, 0}) == 0);
  CHECK(sv::rtcw_tester_room(*p.r, 0, {1, 0, 0}) == 72);
  const float wall = sv::rtcw_tester_room(*p.r, 0, {0, 1, 0});
  CHECK(wall > 40 && wall < 50);
}

namespace {

constexpr std::string_view kZombie =
    R"({"classname" "ai_warzombie" "ainame" "dead" "origin" "150 0 24" "angle" "180"})";

// The client slot of the passage's one character; -1 while it is not in.
int32_t character(const Passage& p) {
  return p.r->campaign.casts.empty() ? -1 : p.r->campaign.casts[0].slot;
}

}  // namespace

TEST(he_backs_off_from_one_that_strikes_with_its_hands) {
  Passage p(kStays, kZombie);
  p.pass(500);
  p.stand({60, 0, 24.125f});
  const int32_t it = character(p);
  CHECK(it > 0);
  const sv::RtcwTesterFoe foe = sv::rtcw_tester_foe(*p.r, 0, -1);
  CHECK(foe.slot == it && foe.brawls && foe.stands == 180);
  CHECK(sv::rtcw_tester_backs(*p.r, 0, foe).x < -0.7f);
  p.stand({-80, 0, 24.125f});  // his back to the wall
  CHECK(sv::rtcw_tester_backs(*p.r, 0, foe).x > -0.1f);
}

TEST(a_quiet_man_picks_no_fight_far_off) {
  using M = sv::RtcwTesterManner;
  Passage p(kStays, kZombie);
  p.pass(500);
  p.stand({-60, 0, 24.125f});
  const int32_t it = character(p);
  CHECK(sv::rtcw_tester_foe(*p.r, 0, -1).slot == it);
  CHECK(sv::rtcw_tester_foe(*p.r, 0, -1, M::kWaits).slot == -1);
  CHECK(sv::rtcw_tester_foe(*p.r, 0, -1, M::kWaits, it).slot == it);
}

TEST(a_kill_is_a_step_and_so_is_what_he_breaks) {
  Passage p(kStays, std::string(kZombie) +
                        R"({"classname" "func_explosive" "model" "*3" "targetname" "pane")"
                        R"( "spawnflags" "4" "type" "glass" "health" "5"})");
  constexpr std::array<sv::RtcwTesterStep, 2> kPlan = {
      {{sv::RtcwTesterGoal::kKill, "dead", {150, 0, 24}},
       {sv::RtcwTesterGoal::kBreak, "pane", {600, 0, 24}}}};
  gc::RtcwPlayerState& ps = p.r->game.clients[0];
  ps.stats[gc::kRtcwStatHealth] = 1000;
  ps.weapons[0] |= 1 << gc::kRtcwWeaponMp40;
  ps.ammo[size_t(gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40))] = 300;
  sv::RtcwTester t;
  t.plan = kPlan;
  p.play(t, 60'000);
  CHECK(t.fault.empty() && t.step == 2);
}

TEST(a_trigger_that_goes_off_but_once_is_a_step_done) {
  Passage p(kStays, R"({"classname" "ai_trigger" "model" "*8" "ainame" "player" "target" "here"})");
  constexpr std::array<sv::RtcwTesterStep, 1> kPlan = {
      {{sv::RtcwTesterGoal::kTrigger, "here", {}}}};
  sv::RtcwTester t;
  t.plan = kPlan;
  p.play(t, 20'000);
  CHECK(t.fault.empty() && t.step == 1);
  CHECK(p.r->game.clients[0].origin[1] > 11);  // up to it, by the wall
}

TEST(one_that_goes_off_on_his_way_is_done_though_another_has_its_name) {
  Passage p(kStays, R"({"classname" "ai_trigger" "model" "*8" "ainame" "player" "target" "here"}
{"classname" "ai_trigger" "ainame" "player" "target" "here" "origin" "1150 0 264"})");
  constexpr std::array<sv::RtcwTesterStep, 1> kPlan = {
      {{sv::RtcwTesterGoal::kTrigger, "here", {}}}};
  sv::RtcwTester t;
  t.plan = kPlan;
  p.play(t, 20'000);
  CHECK(t.step == 1 && p.r->game.clients[0].origin[0] < 700);
}

TEST(a_place_to_keep_to_is_done_once_he_has_stood_there_long_enough) {
  Passage p;
  constexpr int32_t kStaysMs = 3000;
  constexpr std::array<sv::RtcwTesterStep, 2> kPlan = {
      {{sv::RtcwTesterGoal::kPlace, "wait here", {120, 0, 24}, 0, kStaysMs},
       {sv::RtcwTesterGoal::kPlace, "back", {0, 0, 24}}}};
  sv::RtcwTester t;
  t.plan = kPlan;
  p.play(t, 1500);
  const int32_t came = t.there_since;
  CHECK(came >= 0 && t.step == 0);
  p.play(t, 1500);
  CHECK(t.there_since == came && std::fabs(p.r->game.clients[0].origin[0] - 120) < 40);
  p.play(t, 6000);
  CHECK(t.step == 2 && t.step_ms[0] - came >= kStaysMs && t.step_ms[0] - came < kStaysMs + 100);
}

TEST(shut_off_he_comes_to_the_place_that_unlocks_the_door) {
  Passage p(R"( "key" "-1" "wait" "-1" "targetname" "gate")",
            R"({"classname" "target_lock" "targetname" "free" "target" "gate" "key" "0"})"
            R"({"classname" "trigger_once" "model" "*8" "target" "free"})");
  CHECK(p.way(kTop).empty());
  sv::RtcwTester t;
  t.plan = kUp;
  p.play(t, 60'000);
  CHECK(t.step == 1);
}
