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
    {1000, 1300, 0, 200, gc::kRtcwSurfLadder},  // a cliff with a ladder up its face
    {1290, 1300, 200, 500},                     // the end
}};
constexpr Vec3f kTop{1150, 0, 224};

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
                   std::string_view boards = "5") {
    br::BrushWorld world;
    world.models.resize(1);
    for (const Box& b : kPassage) world.models[0].push_back(brush(b));
    const Box whole{-100, 1300, -32, 500};
    world.models[0].push_back(brush(whole, -80, -64));
    world.models[0].push_back(brush(whole, 64, 80));
    world.models[0].push_back(brush({-116, -100, -32, 500}));
    world.models.push_back({brush({700, 712, 1, 120})});
    world.models.push_back({brush({800, 808, 1, 499})});
    world.models.push_back({brush({640, 648, 40, 48}, 60, 64)});  // a button on the wall
    std::string text = R"({"classname" "worldspawn"}
{"classname" "info_player_start" "origin" "0 0 24"}
{"classname" "func_explosive" "model" "*2" "spawnflags" "4" "type" "wood" "health" ")";
    text += std::string(boards) + R"("}
{"classname" "ai_trigger" "ainame" "player" "target" "reached" "origin" "1150 0 224"}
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

  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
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

TEST(a_door_nobody_opens_ends_the_way) {
  Passage p(R"( "key" "-1")");
  CHECK(p.way({600, 0, 24}).size() > 10);
  CHECK(p.way(kTop).empty());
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
  CHECK(sv::rtcw_tester_plan("escape1").size() == 17 && sv::rtcw_tester_plan("hall").empty());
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
  // Between the two he keeps the one in his hands.
  CHECK(sv::rtcw_tester_gun(ps, 400) == gc::kRtcwWeaponMp40);
  ps.weapon = gc::kRtcwWeaponFg42scope;
  CHECK(sv::rtcw_tester_gun(ps, 400) == gc::kRtcwWeaponFg42scope);
}

TEST(cover_is_the_nearest_place_nobody_sees) {
  Passage p;
  // Seen from high over the start, he goes down behind the ledge.
  p.r->game.clients[0].origin[0] = 350;
  p.r->game.clients[0].origin[2] = 76.125f;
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
