// QUAKE II'S WEAPONS FIRED BY QUAKE III ARENA'S RULES (`cr_items q2`): the shots are Quake II's own
// code (games/q2/defs/q2_shots.hpp) and numbers (games/q2/defs/q2_arms.hpp), from Quake II's
// muzzle; the world they meet, the blows, the marks and the scoring are these rules'. A line hit
// pushes by the weapon's knockback, a bolt by its 1 and a rocket's own hit not at all. A line of a
// lent weapon doesn't glance off Team Arena's sphere: it ends there.
//
// ge:summary Quake II's weapons fired by Quake III Arena's rules: a host of the shared shots,
// ge:summary missiles
// ge:keywords worn-shots cr_items q2-arms fire_worn_q2 fire_owed_q2 chaingun-burst bfg-charge host
// ge:keywords remix one-path water-turns-bullets rail
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_q2_arms_test.cpp
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_REMIX_Q2_Q3
#include <algorithm>
#include <vector>

#include "shooters_edge/games/q2/defs/q2_shots.hpp"
#include "shooters_edge/games/q2/defs/q2_whole_aim.hpp"
#include "shooters_edge/games/q3/server/q3_antilag.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/games/q3/server/q3_shot_internal.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server::detail::q3_shot {

namespace {

using Axes = gc::Q2Axes<sh::Vec3f>;
using Barrel = gc::Q2Barrel<sh::Vec3f>;

constexpr int32_t kBallLifeMs = 20000;  // how long the BFG's ball flies before it goes off

Axes axes_of(const sh::ViewAxes& a) { return {a.forward, a.right, a.up}; }

// These rules' world as a host of Quake II's shots: `shot` of weapon `arm`, each round `each`
// strong.
struct Rounds {
  Shot& shot;
  const gc::Q2Arm& arm;
  int32_t each, knock, means;
  Axes aim;
  bool counted = false;  // the shot's one hit, told to the scores once
  std::vector<int32_t>
      passed{};  // the bodies the rail went through, out of the space until it ends
  int hits = 0;

  gc::Q3Trace line(sh::Vec3f from, sh::Vec3f to) const {
    return q3_shot_trace(shot.g, *shot.hits, from, to, shot.me());
  }
  static bool clear(const gc::Q3Trace& m) { return m.fraction >= 1; }
  static sh::Vec3f end(const gc::Q3Trace& m) { return m.end; }
  float crandom() const { return shot.g.rand.spread(); }
  bool liquid(sh::Vec3f at) const {
    return (q3_point_contents(shot.g.space, shot.g.ents, at, gc::kQ3EntityNone) &
            gc::kQ3MaskWater) != 0;
  }
  gc::Q2Surface<sh::Vec3f> surface(sh::Vec3f from, sh::Vec3f to) const {
    const gc::Q3Trace in =
        q3_trace(shot.g.space, shot.g.ents, from, {}, {}, to, gc::kQ3EntityNone, gc::kQ3MaskWater);
    if (in.fraction >= 1) return {};
    const gc::Q2Liquid kind = (in.contents & gc::kQ3Water) != 0   ? gc::Q2Liquid::water
                              : (in.contents & gc::kQ3Slime) != 0 ? gc::Q2Liquid::slime
                                                                  : gc::Q2Liquid::lava;
    return {kind, in.end, in.normal};
  }
  static Axes turned(sh::Vec3f from, sh::Vec3f to) { return gc::q2_whole_axes(from, to); }
  // The window draws a round's way through water itself.
  static void splash(const gc::Q2Surface<sh::Vec3f>&) {}
  static void bubbles(sh::Vec3f, sh::Vec3f) {}

  void strike(gc::Q3Trace m, sh::Vec3f /*dir*/) {
    if (clear(m) || !takes_mark(m)) return;
    Q3Ent& target = shot.g.ents[m.entity];
    if (target.take_damage) {
      if (!counted && q3_counts_as_hit(shot.g, target, shot.me())) {
        counted = true;
        ++shot.c.accuracy_hits;
      }
      shot.hurt(target, m.end, each, means, knock);
      return;
    }
    m.end = gc::q3_snap_towards(m.end, shot.muzzle);
    Q3Ent& told = q3_temp_entity(shot.g, m.end, gc::kQ3EvBulletHitWall);
    told.s.other_entity = shot.me();
    told.s.event_parm = q3_dir_byte(m.normal);
    told.s.weapon = shot.by.s.weapon;
  }
  bool through(const gc::Q3Trace& m, sh::Vec3f dir, sh::Vec3f& from) {
    if (m.entity >= gc::kQ3EntityWorld) return false;
    Q3Ent& target = shot.g.ents[m.entity];
    if (target.take_damage) {
      sh::Vec3f met, off;
      if (q3_sphere_glance(shot.g, target, dir, m.end, met, off) == Q3Glance::bounces) return false;
      hits += q3_counts_as_hit(shot.g, target, shot.me());
      shot.hurt(target, m.end, each, means, knock);
    }
    if ((m.contents & gc::kQ3Solid) != 0) return false;
    passed.push_back(m.entity);
    q3_unlink(shot.g.space, target);
    from = m.end;
    return true;
  }
  void rail_end(sh::Vec3f start, const gc::Q3Trace& m) {
    for (const int32_t n : passed) q3_link(shot.g.space, shot.g.ents[n]);
    Q3Ent& told = q3_temp_entity(shot.g, gc::q3_snap_towards(m.end, start), gc::kQ3EvRailTrail);
    told.s.event_parm = !clear(m) && takes_mark(m) ? q3_dir_byte(m.normal) : kNoMark;
    told.s.client = shot.by.s.client;
    gc::q3_put(told.s.origin2, start);
    reward_rail(shot, hits);
  }

  Barrel from_muzzle(const Axes& ax, float across, float up) const {
    const sh::Vec3f origin = gc::q3_vec(shot.by.s.pos.base);
    const auto height = static_cast<float>(shot.c.ps.view_height);
    return {origin, gc::q2_muzzle(origin, height, ax, arm.forward, across) + ax.up * up, ax};
  }
  Barrel barrel(float turn) const {
    if (turn == 0) return from_muzzle(aim, arm.right, 0);
    const float* view = shot.c.ps.view_angles;
    const float turned_view[3] = {view[0], view[1] + turn, view[2]};
    return from_muzzle(axes_of(gc::q3_view_axes(turned_view)), arm.right, 0);
  }
  Barrel barrel_at(float across, float up) const { return from_muzzle(aim, across, up); }
  // Where a missile leaves: the muzzle, or short of what stands between it and the shooter.
  sh::Vec3f launch_at() const {
    const Barrel b = barrel(0);
    const gc::Q3Trace m = line(b.reach_from, b.start);
    return clear(m) ? b.start : m.end - aim.forward;
  }
};

Rounds rounds_of(Shot& shot, gc::Q2ArmId id, int32_t weapon) {
  const gc::Q2Arm& arm = gc::q2_arm(id);
  Rounds r{
      shot, arm, shot.hurts(arm.damage_dm), arm.kick, gc::q3_arm(weapon).means, axes_of(shot.aim)};
  // The machinegun's rounds go where its shake tips the view.
  if (id == gc::Q2ArmId::machinegun) {
    const float none[3] = {0, 0, 0};
    const uint32_t draw = gc::q2_pause_draw(static_cast<uint32_t>(shot.c.ps.command_time / 100),
                                            static_cast<uint32_t>(shot.me()));
    const gc::Q2Kick k = gc::q2_shot_kick(id, none, 0, draw);
    const float* view = shot.c.ps.view_angles;
    const float tipped[3] = {view[0] + k.angles[0], view[1] + k.angles[1], view[2] + k.angles[2]};
    r.aim = axes_of(gc::q3_view_axes(tipped));
  }
  return r;
}

// THE CHAINGUN'S HAND, a step each tenth of a second by Quake II's own fire frames
// (`q2_fire_frame`): a bullet a step, two from its fifth step, three from its tenth, round its
// last seven steps while attack is held. Let go before its tenth step, it fires on to it; let
// go later, it fires to the end of its round and spins down for a second before it fires again.
// `attack`: the step is the player's own shot (its first round already taken by his clock); else
// a step his burst still owes, all its rounds taken here. The bullets it fires, 0 for none.
constexpr int32_t kQ2StepMs = 100;
int chain_step(Shot& shot, int32_t weapon, bool attack) {
  Q3Client& c = shot.c;
  const gc::Q2ArmFrames& a = gc::q2_arm(gc::Q2ArmId::chaingun).frames;
  if (c.worn_run < a.fire_from || c.worn_run > a.fire_to) c.worn_run = a.fire_from;  // a new run
  c.worn_run_time = c.ps.command_time;
  int32_t& rounds = c.ps.ammo[weapon];
  const int taken = attack ? 1 : 0;
  const int have = rounds < 0 ? 3 : rounds + taken;
  int held_shots = 0;
  const int shots =
      gc::q2_fire_frame(a, gc::Q2Held::chaingun, c.worn_run, held_shots, attack, have);
  if (rounds >= 0) rounds -= std::max(shots - taken, 0);
  if (c.worn_run == a.fire_to + 1) {  // its spin down: frames to the end of its fire run
    c.ps.weapon_time = std::max(c.ps.weapon_time, (a.last_fire - a.fire_to) * kQ2StepMs);
    c.worn_run = 0;
  }
  return shots;
}

// The chaingun's burst a let-go attack still owes: a step each tenth of a second its clock
// passes without a shot of his own.
void chain_burst(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  const gc::Q2ArmFrames& a = gc::q2_arm(gc::Q2ArmId::chaingun).frames;
  if (c.worn_run < a.fire_from || c.worn_run > a.fire_to || e.health <= 0) return;
  const int32_t weapon = c.ps.weapon;
  const Q3Wear* wear = g.set.wear;
  const profiles::WeaponRow* row =
      wear != nullptr && weapon >= 0 && weapon < gc::kQ3WeaponCount ? wear->arm[weapon] : nullptr;
  if (row == nullptr || !profiles::fire_is_q2(row->fire) ||
      q3_worn_q2_id(*row) != gc::Q2ArmId::chaingun) {
    c.worn_run = 0;  // put away: the burst ends with it
    return;
  }
  while (c.worn_run >= a.fire_from && c.worn_run <= a.fire_to &&
         c.ps.command_time - c.worn_run_time >= kQ2StepMs) {
    const int32_t at = c.worn_run_time + kQ2StepMs;
    Shot shot = take_aim(g, e);
    shot.hits = wear->hits;
    const int count = chain_step(shot, weapon, false);
    c.worn_run_time = at;
    if (count == 0) continue;
    ++c.accuracy_shots;
    q3_add_event(g, e, gc::kQ3EvFireWeapon, 0);
    Rounds rounds = rounds_of(shot, gc::Q2ArmId::chaingun, weapon);
    gc::q2_fire_rounds(rounds, gc::Q2ArmId::chaingun, count);
  }
}

}  // namespace

void fire_worn_q2(Shot& shot, const profiles::WeaponRow& row, int32_t weapon, bool whole) {
  Q3Game& g = shot.g;
  const gc::Q2ArmId id = q3_worn_q2_id(row);
  const gc::Q2Arm& arm = gc::q2_arm(id);
  Rounds rounds = rounds_of(shot, id, weapon);
  switch (id) {
    case gc::Q2ArmId::blaster:
    case gc::Q2ArmId::hyperblaster: {
      gc::Q3Missile bolt{};
      bolt.damage = arm.damage_dm;
      bolt.life_ms = static_cast<int32_t>(gc::kQ2BoltLife * 1000);
      launch_worn(shot, gc::kQ3PlasmaGun,
                  flight(shot, rounds.launch_at(), shot.aim.forward * gc::kQ2BoltSpeed, false),
                  bolt)
          .knock = arm.kick;
      return;
    }
    case gc::Q2ArmId::shotgun:
    case gc::Q2ArmId::super_shotgun:
    case gc::Q2ArmId::machinegun:
    case gc::Q2ArmId::chaingun: {
      const int count = id == gc::Q2ArmId::chaingun ? chain_step(shot, weapon, true) : 1;
      // The super shotgun's last shell alone is one half, straight ahead.
      gc::q2_fire_rounds(rounds, id, count, whole ? 2 : 1);
      return;
    }
    case gc::Q2ArmId::grenade_launcher: {
      const sh::Vec3f rate = gc::q2_grenade_throw(rounds, rounds.aim, gc::kQ2GrenadeSpeed);
      gc::Q3Missile grenade{};
      grenade.blast = arm.damage_dm;
      grenade.radius = static_cast<int32_t>(gc::kQ2GrenadeRadius);
      grenade.life_ms = static_cast<int32_t>(gc::kQ2GrenadeFuse * 1000);
      grenade.bounces = true;
      launch_worn(shot, weapon, flight(shot, rounds.launch_at(), rate, true), grenade)
          .other_bounce = &shot.g.set.wear->bounce;
      return;
    }
    case gc::Q2ArmId::rocket_launcher: {
      gc::Q3Missile rocket{};
      rocket.damage = arm.damage_dm + gc::q2_rocket_extra(g.rand.unit());
      rocket.blast = gc::kQ2RocketSplash;
      rocket.radius = static_cast<int32_t>(gc::kQ2RocketRadius);
      rocket.life_ms = static_cast<int32_t>(gc::kQ2RocketLife * 1000);
      launch_worn(shot, weapon,
                  flight(shot, rounds.launch_at(), shot.aim.forward * gc::kQ2RocketSpeed, false),
                  rocket)
          .knock = arm.kick;
      return;
    }
    case gc::Q2ArmId::bfg:  // the ball leaves its charge after the hand's frames up to its fire
      shot.c.worn_ball_at =
          shot.c.ps.command_time + (arm.frames.fire_from - arm.frames.last_activate - 1) * 100;
      return;
    case gc::Q2ArmId::railgun:
      rounds.knock = gc::kQ2RailKickDm;
      gc::q2_rail(rounds, rounds.barrel(0));
      return;
    default:
      return;
  }
}

void fire_owed_q2(Q3Game& g, Q3Ent& e) {
  const Q3LagScope lag(g, e);
  chain_burst(g, e);
  Q3Client& c = g.client_of(e);
  if (c.worn_ball_at == 0 || c.ps.command_time < c.worn_ball_at) return;
  c.worn_ball_at = 0;
  if (e.health <= 0 || g.set.wear == nullptr) return;  // dead while it charged: it never leaves
  Shot shot = take_aim(g, e);
  shot.hits = g.set.wear->hits;
  const gc::Q2Arm& arm = gc::q2_arm(gc::Q2ArmId::bfg);
  const Rounds rounds = rounds_of(shot, gc::Q2ArmId::bfg, gc::kQ3Bfg);
  gc::Q3Missile ball{};
  ball.damage = arm.damage_dm;
  ball.blast = gc::kQ2BfgSplash;
  ball.radius = static_cast<int32_t>(gc::kQ2BfgRadius);
  ball.life_ms = kBallLifeMs;
  Q3Ent& m = launch_worn(
      shot, gc::kQ3Bfg, flight(shot, rounds.launch_at(), shot.aim.forward * gc::kQ2BfgSpeed, false),
      ball);
  m.knock = 0;
  m.lasers_at = g.level.time + kQ2LaserMs;
}

}  // namespace shooters_edge::server::detail::q3_shot
#endif  // SE_REMIX_Q2_Q3
