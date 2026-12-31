// Another game's weapons fired in Return to Castle Wolfenstein's campaign and match rules: lines,
// a cut, nails, a grenade, a rocket and a discharge, on a written yard.
//
// ge:summary Tests: Quake's, Quake II's and Quake III Arena's shots struck by this game's rules
// ge:keywords rtcw classic-remix sv_wear worn-shots pellets rail nail rocket discharge test
// ge:skill classic shooter
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#endif
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

// Three players on a floor with a wall 400 east: 0 and 1 on one side, 2 on the other.
struct Yard {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;

  explicit Yard(const char* wear) {
    br::BrushWorld world;
    world.models.resize(1);
    const float floor_lo[3] = {-900, -900, -32}, floor_hi[3] = {900, 900, 0};
    const float wall_lo[3] = {400, -900, 0}, wall_hi[3] = {432, 900, 512};
    world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
    world.models[0].push_back(br::box_brush(wall_lo, wall_hi));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.release = gc::RtcwRelease::kMulti;
    r.set.game_type = gc::kRtcwGameObjective;
    r.set.map_name = "yard";
    r.set.max_clients = 4;
    r.set.wear = wear;
    std::string all = "{\n\"classname\" \"worldspawn\"\n}\n";
    for (const std::string side : {"red", "blue"})
      all += "{\n\"classname\" \"team_CTF_" + side + "spawn\"\n\"spawnflags\" \"3\"\n" +
             "\"origin\" \"-800 " + (side == "red" ? "-300" : "300") + " 24\"\n}\n";
    CHECK_MSG(sv::rtcw_rules_start(r, all, sv::rtcw_brush_collide(*tracer), now, 7), r.fault);
    for (int slot = 0; slot < 3; ++slot) {
      CHECK(sv::rtcw_rules_connect(r, slot, "\\name\\p", true).empty());
      sv::rtcw_rules_begin(r, slot);
      sv::rtcw_rules_typed(r, slot, {"team", slot < 2 ? "r" : "b", "0", "0", "0", "0", "0"});
      ps(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
      health(slot) = 100;
    }
    stand(0, 0);
    stand(1, -600);
    stand(2, 100);
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  int32_t& health(int slot) { return ps(slot).stats[gc::kRtcwStatHealth]; }
  void stand(int slot, float x, float y = 0) {
    gc::RtcwPlayerState& p = ps(slot);
    p.origin[0] = x, p.origin[1] = y, p.origin[2] = 24;
    p.view_angles[0] = p.view_angles[1] = p.view_angles[2] = 0;
    p.ground_entity = gc::kRtcwEntityWorld;
    sv::rtcw_show_player(*rules, slot, true);
  }
  void fire(int32_t weapon, int32_t rounds = 0) {
    ps(0).weapon = weapon;
    const int32_t before = ps(0).event_sequence;
    gc::rtcw_add_event(ps(0), gc::kRtcwMpEventFire, rounds);
    sv::rtcw_fire_events(*rules, 0, before);
  }
  void run(int frames) {
    for (int i = 0; i < frames; ++i) sv::rtcw_rules_frame(*rules, now += 50);
  }
};

}  // namespace

#if SE_BUILT_Q1
TEST(a_worn_shotguns_pellets_are_one_blow) {
  Yard y("q1");
  y.fire(gc::kRtcwMpWeaponLuger);
  // Six pellets of 4, all of them met at this range.
  CHECK_MSG(y.health(2) == 76, std::to_string(y.health(2)));
}

TEST(nails_fly_strike_and_are_gone) {
  Yard y("q1");
  y.fire(gc::kRtcwMpWeaponMauser);
  CHECK(y.rules->missiles.size() == 1 && y.health(2) == 100);
  const auto& flies = y.rules->game.ents[size_t(y.rules->missiles[0].entity)];
  CHECK(flies.s.pos.kind == gc::kRtcwTrLinear && flies.s.pos.delta[0] == 1000);
  y.run(4);
  CHECK_MSG(y.health(2) == 91, std::to_string(y.health(2)));
  CHECK(y.rules->missiles.empty());
  // One that meets the wall hurts nobody.
  y.stand(2, -300);
  y.fire(gc::kRtcwMpWeaponMauser);
  y.run(12);
  CHECK(y.health(2) == 91 && y.rules->missiles.empty());
}

TEST(quakes_nailgun_fires_its_right_barrel_then_its_left_from_quakes_height) {
  Yard y("q1");
  y.stand(2, -300);
  y.fire(gc::kRtcwMpWeaponMauser);
  y.fire(gc::kRtcwMpWeaponMauser);
  y.fire(gc::kRtcwMpWeaponVenom);  // the super nailgun has one barrel
  CHECK(y.rules->missiles.size() == 3);
  const auto from = [&y](size_t n) -> const float(&)[3] {
    return y.rules->game.ents[size_t(y.rules->missiles[n].entity)].s.pos.base;
  };
  CHECK(from(0)[1] == -4 && from(1)[1] == 4 && from(2)[1] == 0);  // east: the right is south
  // 6 under the eye, as at home.
  CHECK(from(0)[2] == 24 + float(y.ps(0).view_height) - 6 && from(2)[2] == from(0)[2]);
}

TEST(a_worn_rocket_does_its_own_strike_and_blast) {
  Yard y("q1");
  y.health(2) = 300;
  y.stand(2, 300);
  y.fire(gc::kRtcwMpWeaponPanzerfaust);
  y.run(8);
  const int32_t taken = 300 - y.health(2);
  CHECK_MSG(taken >= 100 && taken < 120, std::to_string(taken));
  CHECK(y.health(0) == 100);  // 300 away, past the blast's reach
}

TEST(a_worn_grenade_bursts_on_a_body_or_at_its_end) {
  Yard y("q1");
  y.stand(2, 300);
  y.ps(0).view_angles[0] = 15;
  y.fire(gc::kRtcwMpWeaponGrenadeLauncher);
  y.run(12);
  CHECK_MSG(y.health(2) <= 0, std::to_string(y.health(2)));
  Yard alone("q1");
  alone.stand(2, -300);
  alone.fire(gc::kRtcwMpWeaponGrenadeLauncher);
  alone.run(48);
  CHECK(alone.rules->missiles.size() == 1 && alone.rules->missiles[0].burst_at < 0);
  alone.run(3);
  CHECK(alone.rules->missiles[0].burst_at > 0);
}

TEST(the_lightning_gun_in_the_water_lets_everything_go) {
  Yard y("q1");
  y.rules->perils[0].depth = 2;
  const int32_t cells = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponFlamethrower).ammo_of;
  y.ps(0).ammo[cells] = 20;
  y.fire(gc::kRtcwMpWeaponFlamethrower);
  CHECK(y.ps(0).ammo[cells] == 0);
  CHECK(y.health(0) <= 0 && y.health(2) <= 0);
}

TEST(a_worn_blade_and_a_beam_reach_no_further_than_their_own) {
  Yard y("q1");
  y.stand(2, 60);
  y.fire(gc::kRtcwMpWeaponKnife);
  y.run(3);
  CHECK(y.health(2) == 100);  // still on its way
  y.run(1);
  CHECK_MSG(y.health(2) == 80, std::to_string(y.health(2)));
  y.stand(2, 100);
  y.fire(gc::kRtcwMpWeaponKnife);
  y.run(4);
  CHECK(y.health(2) == 80);
  // The one who swung it dies first: it never lands.
  y.stand(2, 60);
  y.fire(gc::kRtcwMpWeaponKnife);
  y.health(0) = 0;
  y.run(4);
  CHECK(y.health(2) == 80);
  y.health(0) = 100;
  y.fire(gc::kRtcwMpWeaponFlamethrower);
  CHECK_MSG(y.health(2) == 50, std::to_string(y.health(2)));  // once, whatever lines met it
}
#endif

#if SE_BUILT_Q2
TEST(a_rail_goes_through_everyone_on_its_way) {
  Yard y("q2");
  y.rules->set.friendly_fire = true;
  y.stand(1, 200);
  y.health(1) = y.health(2) = 300;
  y.fire(gc::kRtcwMpWeaponMauser);
  CHECK_MSG(y.health(2) == 200, std::to_string(y.health(2)));
  CHECK_MSG(y.health(1) == 200, std::to_string(y.health(1)));
}

TEST(quake_twos_ball_burns_all_it_passes_and_sweeps_as_it_bursts) {
  Yard y("q2");
  y.stand(2, 200, 120);  // beside its way
  y.health(2) = 900;
  y.ps(0).ammo[gc::rtcw_mp_weapon(gc::kRtcwMpWeaponTesla).ammo_of] = 60;
  y.fire(gc::kRtcwMpWeaponTesla);
  y.run(15);
  CHECK(y.rules->missiles.empty());  // it charges
  y.run(1);
  CHECK(y.rules->missiles.size() == 1);
  CHECK(y.ps(0).ammo[gc::rtcw_mp_weapon(gc::kRtcwMpWeaponTesla).ammo_of] == 10);
  y.run(10);
  const int32_t passing = 900 - y.health(2);
  CHECK(passing > 0 && passing % gc::kQ2BfgLaserDm == 0);
  CHECK(y.health(0) == 100);
  y.run(40);  // it has met the wall
  CHECK(900 - y.health(2) > passing + 50);
}
#endif

#if SE_BUILT_Q2
TEST(quake_twos_rounds_land_by_the_step_and_count_as_one_blow) {
  Yard y("q2");
  y.health(2) = 900;
  y.fire(gc::kRtcwMpWeaponLuger);  // the shotgun: 12 pellets of 4, all met this near
  CHECK_MSG(y.health(2) == 900 - 48, std::to_string(y.health(2)));
  y.fire(gc::kRtcwMpWeaponVenom, 3);  // the chaingun at full speed
  CHECK_MSG(y.health(2) == 900 - 48 - 18, std::to_string(y.health(2)));
}

TEST(quake_twos_grenades_keep_their_true_aim) {
  Yard y("q2");
  y.stand(2, -300);
  y.ps(0).view_angles[1] = 1.9f;
  constexpr int kThrown = 40;  // each a little to a side by chance: the middle of them tells
  double middle = 0;
  for (int n = 0; n < kThrown; ++n) {
    y.fire(gc::kRtcwMpWeaponGrenadeLauncher);
    const auto& flies = y.rules->game.ents[size_t(y.rules->missiles.back().entity)];
    middle += double(flies.s.pos.delta[1]) / double(flies.s.pos.delta[0]) / kThrown;
  }
  middle *= 57.29578;
  CHECK(y.rules->missiles.size() == size_t(kThrown));
  CHECK_MSG(middle > 1.6 && middle < 2.2, std::to_string(middle));  // aimed at 1.9, not 1
}
#endif

#if SE_BUILT_Q3
TEST(quake_threes_shots_are_its_own) {
  Yard y("q3");
  y.health(2) = 900;
  y.stand(2, 60);
  y.fire(gc::kRtcwMpWeaponFg42);  // the shotgun: 11 pellets of 10
  CHECK_MSG(y.health(2) == 790, std::to_string(y.health(2)));
  y.stand(2, 40);
  y.fire(gc::kRtcwMpWeaponKnife);  // the gauntlet
  CHECK_MSG(y.health(2) == 740, std::to_string(y.health(2)));
  y.stand(2, 100);
  y.fire(gc::kRtcwMpWeaponKnife);
  y.fire(gc::kRtcwMpWeaponLuger);  // the machinegun, 5 in a match of teams
  CHECK_MSG(y.health(2) == 735, std::to_string(y.health(2)));
  y.fire(gc::kRtcwMpWeaponGrenadeLauncher);
  const auto& flies = y.rules->game.ents[size_t(y.rules->missiles[0].entity)];
  CHECK(flies.s.pos.kind == gc::kRtcwTrGravity && flies.s.pos.delta[2] > 100);  // aimed higher
}
#endif

TEST(with_nothing_worn_every_weapon_is_itself) {
  Yard y("");
  y.stand(2, 50);
  y.fire(gc::kRtcwMpWeaponKnife);
  CHECK(y.rules->missiles.empty() && y.health(2) < 100);
}
