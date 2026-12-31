// QUAKE'S WEAPONS FIRED BY QUAKE III ARENA'S RULES (`cr_items q1`): the shots are Quake's own code
// (games/q1/defs/q1_shots.hpp) and numbers (games/q1/defs/q1_arms.hpp), from Quake's gun and eye;
// the world they meet, the blows, the marks and the scoring are these rules'. The axe swings on the
// press and cuts a fifth of a second later, as at home.
//
// ge:summary Quake's weapons fired by Quake III Arena's rules: a host of the shared shots, missiles
// ge:keywords worn-shots cr_items q1-arms fire_worn_q1 cut_worn_q1 axe nails lightning host
// ge:keywords remix one-path
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_q1_arms_test.cpp
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_REMIX_Q1_Q3
#include "shooters_edge/games/q1/defs/q1_shots.hpp"
#include "shooters_edge/games/q3/server/q3_shot_internal.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server::detail::q3_shot {

namespace {

using Axes = gc::ShotAxes<sh::Vec3f>;

constexpr int32_t whole_ms(float s) { return static_cast<int32_t>(s * 1000); }

Axes axes_of(const Shot& shot) { return {shot.aim.forward, shot.aim.right, shot.aim.up}; }
sh::Vec3f origin_of(const Shot& shot) { return gc::q3_vec(shot.by.s.pos.base); }

// These rules' world as a host of Quake's shots: `shot`, whose kills are told by `means`.
struct Shots {
  Shot& shot;
  int32_t means;
  bool counted = false;  // the shot's one hit, told to the scores once

  gc::Q3Trace line(sh::Vec3f from, sh::Vec3f to) const {
    return q3_shot_trace(shot.g, *shot.hits, from, to, shot.me());
  }
  static bool clear(const gc::Q3Trace& m) { return m.fraction >= 1 || !takes_mark(m); }
  int body(const gc::Q3Trace& m) const {
    if (m.entity < 0 || m.entity >= gc::kQ3EntityWorld) return -1;
    return shot.g.ents[m.entity].take_damage ? m.entity : -1;
  }
  float crandom() const { return shot.g.rand.spread(); }

  void pellet(const gc::Q3Trace& m, bool harmed) const {
    const bool flesh = harmed && is_flesh(shot.g.ents[m.entity]);
    Q3Ent& told = q3_temp_entity(shot.g, gc::q3_snap_towards(m.end, shot.muzzle),
                                 flesh ? gc::kQ3EvBulletHitFlesh : gc::kQ3EvBulletHitWall);
    told.s.other_entity = shot.me();
    told.s.event_parm = flesh ? m.entity : q3_dir_byte(m.normal);
    told.s.weapon = shot.by.s.weapon;
  }
  void blow(int body, const gc::Q3Trace& m, sh::Vec3f, float points) {
    Q3Ent& target = shot.g.ents[body];
    if (!counted && q3_counts_as_hit(shot.g, target, shot.me())) {
      counted = true;
      ++shot.c.accuracy_hits;
    }
    shot.hurt(target, m.end, shot.hurts(static_cast<int32_t>(points)), means);
  }
  void strike(gc::Q1Strike by, const gc::Q3Trace& m, int body, sh::Vec3f, float points) {
    Q3Ent& target = shot.g.ents[body];
    if (is_flesh(target)) end_mark(m, gc::kQ3EvMissileHit).s.other_entity = body;
    if (by == gc::Q1Strike::lightning) shot.count_hit(target);  // the axe's are not scored
    shot.hurt(target, m.end, shot.hurts(static_cast<int32_t>(points)), means);
  }
  void rings(const gc::Q3Trace& m) const { end_mark(m, gc::kQ3EvMissileMiss); }
  sh::Vec3f wall(sh::Vec3f from, sh::Vec3f to) const {
    return q3_trace(shot.g.space, shot.g.ents, from, {}, {}, to, shot.me(), gc::kQ3Solid).end;
  }
  static void beam(sh::Vec3f, sh::Vec3f) {}  // the window draws a held beam itself

  // Where a cut or a beam ended, told as the held weapon's.
  Q3Ent& end_mark(const gc::Q3Trace& m, int32_t event) const {
    Q3Ent& told = q3_temp_entity(shot.g, m.end, event);
    told.s.event_parm = q3_dir_byte(m.normal);
    told.s.weapon = shot.by.s.weapon;
    return told;
  }
};

}  // namespace

void fire_worn_q1(Shot& shot, const profiles::WeaponRow& row, int32_t weapon, bool whole) {
  using profiles::Fire;
  Shots shots{shot, gc::q3_arm(weapon).means};
  const sh::Vec3f origin = origin_of(shot);
  const Axes aim = axes_of(shot);
  switch (row.fire) {
    case Fire::melee:  // the cut lands after the swing (`q3_lent_turn`)
      shot.c.lent_cut_at = shot.c.ps.command_time + whole_ms(gc::kQ1AxeDelay);
      return;
    case Fire::pellets:
      return gc::q1_pellets(shots, origin, aim, whole && row.count > gc::kQ1ShotgunPellets);
    case Fire::spike: {
      const bool heavy = whole && row.damage > gc::kQ1SpikeDamage;
      const sh::Vec3f from = gc::q1_nail_from(origin, aim, heavy, shot.c.worn_left_barrel);
      if (!heavy) shot.c.worn_left_barrel = !shot.c.worn_left_barrel;
      gc::Q3Missile nail{};
      nail.damage = static_cast<int32_t>(heavy ? gc::kQ1SuperSpikeDamage : gc::kQ1SpikeDamage);
      nail.life_ms = whole_ms(gc::kQ1SpikeLife);
      launch_worn(shot, weapon, flight(shot, from, aim.forward * gc::kQ1SpikeSpeed, false), nail);
      return;
    }
    case Fire::grenade: {
      const sh::Vec3f rate = gc::q1_grenade_throw(shots, aim, shot.c.ps.view_angles[0] == 0);
      gc::Q3Missile grenade{};
      grenade.blast = static_cast<int32_t>(gc::kQ1GrenadeSplash);
      grenade.radius = grenade.blast + kQ3WornQ1BlastReach;
      grenade.life_ms = whole_ms(gc::kQ1GrenadeFuse);
      grenade.bounces = true;
      launch_worn(shot, weapon, flight(shot, origin, rate, true), grenade).other_bounce =
          &shot.g.set.wear->bounce;
      return;
    }
    case Fire::rocket: {
      gc::Q3Missile rocket{};
      rocket.damage = static_cast<int32_t>(gc::q1_rocket_hit(shot.g.rand.unit()));
      rocket.blast = static_cast<int32_t>(gc::kQ1RocketSplash);
      rocket.radius = rocket.blast + kQ3WornQ1BlastReach;
      rocket.life_ms = whole_ms(gc::kQ1RocketLife);
      launch_worn(
          shot, weapon,
          flight(shot, gc::q1_rocket_from(origin, aim), aim.forward * gc::kQ1RocketSpeed, false),
          rocket);
      return;
    }
    case Fire::beam:
      if (shot.by.water_level > 1) return worn_discharge(shot, row, weapon);
      return gc::q1_lightning(shots, origin, aim);
    default:
      return;
  }
}

void cut_worn_q1(Shot& shot) {
  Shots cut{shot, gc::q3_arm(gc::kQ3Gauntlet).means};
  gc::q1_axe(cut, origin_of(shot), axes_of(shot));
}

}  // namespace shooters_edge::server::detail::q3_shot
#endif  // SE_REMIX_Q1_Q3
