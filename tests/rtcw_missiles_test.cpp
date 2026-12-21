// The thrown and launched charges of Return to Castle Wolfenstein's single player: the throw and
// the fuse in numbers, and a grenade, dynamite and a rocket on a written range.
//
// ge:summary Tests: Return to Castle Wolfenstein's grenades, dynamite and rockets
// ge:keywords rtcw missile grenade dynamite rocket throw fuse bounce burst blast test
// ge:skill shooter
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

// A yard with a wall 400 east of the player, and one character's worth of room to stand in.
struct Yard {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;

  Yard() {
    br::BrushWorld world;
    world.models.resize(1);
    struct Slab {
      float lo[3], hi[3];
    };
    for (const Slab& s :
         {Slab{{-900, -900, -32}, {900, 900, 0}}, Slab{{400, -900, 0}, {432, 900, 512}}})
      world.models[0].push_back(br::box_brush(s.lo, s.hi));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    rules->set.map_name = "yard";
    rules->set.max_clients = 4;
    rules->set.skill = 1;
    CHECK_MSG(sv::rtcw_rules_start(*rules,
                                   "{\n\"classname\" \"worldspawn\"\n}\n"
                                   "{\n\"classname\" \"info_player_start\"\n"
                                   "\"origin\" \"0 0 24\"\n}\n",
                                   sv::rtcw_brush_collide(*tracer), now, 3),
              rules->fault);
    CHECK(sv::rtcw_rules_connect(*rules, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(*rules, 0);
    me().origin[2] = 24.125f;
    run(1);
  }

  gc::RtcwPlayerState& me() { return rules->game.clients[0]; }
  int32_t health() { return me().stats[gc::kRtcwStatHealth]; }
  void run(int frames) {
    for (int i = 0; i < frames; ++i) sv::rtcw_rules_frame(*rules, now += 50);
  }
  // The shooter's hand lets go of `weapon`, looking `pitch` down, with `held` on the fuse.
  void fire(int32_t weapon, float pitch, int32_t held = 0) {
    me().weapon = weapon;
    me().aim_spread = 0;
    me().view_angles[0] = pitch;
    me().grenade_time_left = held;
    const int32_t before = me().event_sequence;
    gc::rtcw_add_event(me(), gc::kRtcwSpEventFire);
    sv::rtcw_fire_events(*rules, 0, before);
  }
  const sv::RtcwEnt& thrown() const {
    return rules->game.ents[size_t(rules->missiles.at(0).entity)];
  }
};

bool holds(const sv::RtcwEnt& e, int32_t event) {
  for (const int32_t had : e.s.events)
    if (had == event) return true;
  return false;
}

}  // namespace

TEST(a_throw_follows_the_pitch_and_the_fuse_its_kind) {
  const gc::RtcwCharge& stick = *gc::rtcw_sp_charge(gc::kRtcwWeaponGrenadeLauncher);
  const gc::RtcwCharge& dynamite = *gc::rtcw_sp_charge(gc::kRtcwWeaponDynamite);
  const gc::RtcwCharge& tube = *gc::rtcw_sp_charge(gc::kRtcwWeaponPanzerfaust);
  CHECK(gc::rtcw_sp_charge(gc::kRtcwWeaponMp40) == nullptr);
  const sh::Vec3f hand{0, 0, 60};
  const gc::RtcwThrow level = gc::rtcw_sp_throw(stick, hand, {1, 0, 0}, 0);
  CHECK(std::fabs(sh::length(level.velocity) - 400) < 0.1f && level.velocity.z > 0);
  CHECK(level.from == hand);
  // Tossed underhand: level, from lower and ahead, never softer than a tenth.
  const gc::RtcwThrow down = gc::rtcw_sp_throw(stick, hand, {0.5f, 0, -0.8f}, 60);
  CHECK(down.velocity.z == 0 && std::fabs(down.velocity.x - 104) < 0.1f);
  CHECK(down.from.x == 15 && down.from.z == 36);

  struct Fuse {
    const gc::RtcwCharge& charge;
    int32_t held, burns;
  };
  for (const Fuse& f :
       {Fuse{stick, 0, 2500}, Fuse{stick, 1700, 1700}, Fuse{dynamite, 0, 5000},
        Fuse{dynamite, 900, 5000}, Fuse{dynamite, 2500, 15000}, Fuse{tube, 0, 20000}})
    CHECK_MSG(gc::rtcw_sp_fuse(f.charge, f.held) == f.burns,
              std::string(f.charge.name) + " held " + std::to_string(f.held));

  CHECK(gc::rtcw_sp_load(stick, false).blast == 200 && gc::rtcw_sp_load(stick, true).blast == 100);
  CHECK(gc::rtcw_sp_load(tube, false).speed == 1300 && gc::rtcw_sp_load(tube, true).reach == 120);
  CHECK(gc::rtcw_blast_at(200, 150, 75) == 100 && gc::rtcw_blast_at(200, 150, 150) == 0);
  CHECK(gc::rtcw_sp_eased(100, gc::kRtcwDeathGrenadeSplash, 0) == 25);
  CHECK(gc::rtcw_sp_eased(100, gc::kRtcwDeathDynamiteSplash, 0) == 100);
}

TEST(a_grenade_bounces_off_the_wall_and_bursts_when_its_fuse_ends) {
  Yard t;
  t.fire(gc::kRtcwWeaponGrenadeLauncher, -30, 2000);
  CHECK(t.me().grenade_time_left == 0);
  CHECK(t.rules->missiles.size() == 1);
  float furthest = 0;
  bool bounced = false;
  for (int i = 0; i < 39; ++i) {
    t.run(1);
    furthest = std::max(furthest, t.thrown().r.origin.x);
    bounced = bounced || holds(t.thrown(), sv::kRtcwSpEventBounce);
  }
  CHECK_MSG(furthest > 380 && furthest <= 400, "it flew to " + std::to_string(furthest));
  CHECK(bounced && t.thrown().s.type == sv::kRtcwTypeMissile);
  t.run(1);
  CHECK(holds(t.thrown(), sv::kRtcwSpEventMissileMiss) && t.thrown().s.type == 0);
  t.run(21);
  CHECK(t.rules->missiles.empty());
}

TEST(what_goes_off_at_the_feet_hurts_and_kills) {
  Yard t;
  t.fire(gc::kRtcwWeaponGrenadeLauncher, 89, 100);
  t.run(3);
  // Three quarters of it at this skill, and half of that by one's own hand.
  CHECK_MSG(t.health() > 30 && t.health() < 60, "it left " + std::to_string(t.health()));

  Yard big;
  big.fire(gc::kRtcwWeaponDynamite, 89);
  big.run(100);
  CHECK(big.me().move_type == gc::kRtcwMoveDead);
  CHECK_MSG(big.health() <= gc::kRtcwGibLine, "it left " + std::to_string(big.health()));
  CHECK(!sv::rtcw_is_body(*big.rules, 0) || big.rules->game.ents[0].r.contents == 0);

  Yard held;
  const int32_t before = held.me().event_sequence;
  gc::rtcw_add_event(held.me(), gc::kRtcwSpEventGrenadeSuicide);
  sv::rtcw_fire_events(*held.rules, 0, before);
  CHECK(held.me().move_type == gc::kRtcwMoveDead && held.health() == 0);
}

TEST(dynamite_at_rest_is_set_off_by_a_round) {
  Yard t;
  t.fire(gc::kRtcwWeaponDynamite, 0);
  bool told = false;
  for (const sv::RtcwClientText& line : t.rules->out) told = told || line.text == "dp 5";
  CHECK(told);
  CHECK(!sv::rtcw_missile_shot(*t.rules, t.rules->missiles[0].entity, 6));  // still flying
  t.run(60);
  CHECK(t.rules->missiles.at(0).health > 0);
  CHECK_MSG(t.thrown().r.origin.z < 1, "it lies at z " + std::to_string(t.thrown().r.origin.z));
  CHECK(sv::rtcw_missile_shot(*t.rules, t.rules->missiles[0].entity, 6));
  t.run(1);
  CHECK(t.rules->missiles.at(0).burst_at == t.now);
}

TEST(a_rocket_flies_to_the_wall_kicks_back_and_bursts_there) {
  Yard t;
  t.fire(gc::kRtcwWeaponPanzerfaust, 0);
  CHECK(t.me().velocity[0] < -60);
  t.run(3);
  CHECK(t.rules->missiles.at(0).burst_at < 0);
  t.run(3);
  CHECK(t.rules->missiles.at(0).burst_at > 0);
  CHECK(std::fabs(t.thrown().r.origin.x - 400) < 1);
  CHECK(t.health() == 100);  // 400 away, twice the blast's reach
}
