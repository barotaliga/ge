// The flamethrower in Return to Castle Wolfenstein's multiplayer match on the server
// (rtcw_match_flames.hpp): how far its fire reaches and when, what it takes, the body that goes on
// burning, and whose work that is.
//
// ge:summary Test: Return to Castle Wolfenstein's multiplayer flamethrower: reach, harm, afterburn
// ge:keywords test rtcw match flamethrower flame gout burning on-fire afterburn self-burn
// ge:skill shooter testing
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flames.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr int32_t kStepMs = 50;

// A floor with a wall across it at x 60 to 76, y 200 and up; one of the Axis (0) at the middle,
// one of the Allies (1) and another of the Axis (2) where a test puts them.
struct Yard {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;

  Yard() {
    br::BrushWorld world;
    world.models.resize(1);
    const float floor_low[3] = {-1000, -1000, -32}, floor_high[3] = {1000, 1000, 0};
    const float wall_low[3] = {60, 200, 0}, wall_high[3] = {76, 1000, 200};
    world.models[0].push_back(br::box_brush(floor_low, floor_high));
    world.models[0].push_back(br::box_brush(wall_low, wall_high));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    r->set.release = gc::RtcwRelease::kMulti;
    r->set.game_type = gc::kRtcwGameObjective;
    r->set.map_name = "yard";
    r->set.max_clients = 4;
    std::string all = "{\n\"classname\" \"worldspawn\"\n}\n";
    for (const char* spot : {"red", "blue"})
      all += std::string("{\n\"classname\" \"team_CTF_") + spot +
             "spawn\"\n\"spawnflags\" \"3\"\n\"origin\" \"-900 " + (*spot == 'r' ? "-900" : "900") +
             " 24\"\n}\n";
    CHECK_MSG(sv::rtcw_rules_start(*r, all, sv::rtcw_brush_collide(*tracer), now, 7), r->fault);
    for (int slot = 0; slot < 3; ++slot) {
      CHECK(sv::rtcw_rules_connect(*r, slot, "\\name\\p", true).empty());
      sv::rtcw_rules_begin(*r, slot);
      sv::rtcw_rules_typed(*r, slot, {"team", slot == 1 ? "b" : "r", "0", "0", "0", "0", "0"});
      ps(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
      health(slot) = 100;
      stand(slot, -500, float(-300 * slot));
    }
    stand(0, 0, 0);
    ps(0).weapon = gc::kRtcwMpWeaponFlamethrower;
  }

  gc::RtcwPlayerState& ps(int slot) { return r->game.clients[size_t(slot)]; }
  int32_t& health(int slot) { return ps(slot).stats[gc::kRtcwStatHealth]; }

  void stand(int slot, float x, float y, float pitch = 0) {
    gc::RtcwPlayerState& p = ps(slot);
    p.origin[0] = x;
    p.origin[1] = y;
    p.origin[2] = 24;
    p.view_angles[0] = pitch;
    p.view_angles[1] = p.view_angles[2] = 0;
    sv::rtcw_show_player(*r, slot, true);
  }

  // The level goes on by `frames`, a shot fired in each while `fires`; true once `slot` is hurt.
  bool hurt_within(int slot, int frames, bool fires) {
    const int32_t had = health(slot);
    for (; frames > 0 && health(slot) == had; --frames) step(fires);
    return health(slot) < had;
  }
  void step(bool fires) {
    now += kStepMs;
    if (fires) r->seats[0].last.buttons |= gc::kRtcwButtonAttack;
    if (fires) sv::rtcw_match_fire(*r, 0);
    sv::rtcw_rules_frame(*r, now);
  }
};

}  // namespace

TEST(the_fire_reaches_near_bodies_at_once_and_far_ones_not_at_all) {
  Yard y;
  y.stand(1, 200, 0);
  CHECK(y.hurt_within(1, 8, true));
  CHECK(y.health(1) == 90);         // the fire takes 5, and being alight 5 more at once
  CHECK(y.ps(1).velocity[0] == 0);  // it does not drive the body
  CHECK(y.ps(1).move_time > 0);     // but holds its step
  CHECK(y.r->game.ents[1].s.fire_end == y.now + 2000);

  Yard far;
  far.stand(1, 700, 0);
  CHECK(!far.hurt_within(1, 80, true));
}

TEST(half_the_shots_send_off_fire_and_it_dies_after_two_seconds) {
  Yard y;
  y.stand(1, -500, 0);
  for (int n = 0; n < 6; ++n) y.step(true);
  CHECK(y.r->match.flames.gouts.size() == 3);
  CHECK(y.r->match.flames.gouts.front().size == 61);
  for (int n = 0; n < 36; ++n) y.step(false);
  CHECK(!y.r->match.flames.gouts.empty());
  for (int n = 0; n < 6; ++n) y.step(false);
  CHECK(y.r->match.flames.gouts.empty());
}

TEST(a_body_lit_goes_on_burning_and_then_goes_out) {
  Yard y;
  y.stand(1, 200, 0);
  CHECK(y.hurt_within(1, 8, true));
  y.stand(1, -800, 0);  // out of the fire
  const int32_t left = y.health(1);
  for (int n = 0; n < 60; ++n) y.step(false);
  // Every eighth frame of the two seconds, and no more.
  CHECK(left - y.health(1) >= 20);
  CHECK(left - y.health(1) <= 25);
  const int32_t after = y.health(1);
  for (int n = 0; n < 20; ++n) y.step(false);
  CHECK(y.health(1) == after);
  CHECK(y.ps(1).persistant[sv::kRtcwKeptAttacker] == 0);
}

TEST(a_teammate_burns_only_with_friendly_fire_and_nobody_just_given) {
  Yard y;
  y.stand(2, 200, 0);
  y.r->set.friendly_fire = false;
  CHECK(!y.hurt_within(2, 20, true));
  y.r->set.friendly_fire = true;
  CHECK(y.hurt_within(2, 20, true));

  Yard given;
  given.stand(1, 200, 0);
  given.ps(1).powerups[gc::kRtcwPowerInvulnerable] = given.now + 60000;
  CHECK(!given.hurt_within(1, 20, true));
  CHECK(given.r->game.ents[1].s.fire_end < given.now);
}

TEST(a_wall_keeps_the_fire_from_what_stands_behind_it) {
  Yard y;
  y.stand(0, 0, 400);
  y.stand(1, 120, 400);
  CHECK(!y.hurt_within(1, 30, true));
}

TEST(who_fires_at_its_own_feet_burns) {
  Yard y;
  y.stand(0, 0, 0, 85);
  CHECK(y.hurt_within(0, 2, true));
  Yard ahead;
  CHECK(!ahead.hurt_within(0, 10, true));
}
