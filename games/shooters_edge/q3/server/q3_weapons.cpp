// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S WEAPONS FIRED AND ITS MISSILES FLOWN. What a weapon IS (its row, its spread,
// its missile's numbers, the muzzle) is shooters_edge/q3/defs/q3_arms.hpp's, shared with a client's
// prediction and with other games' rules that wear these weapons; this file is what a shot does in
// a match.
//
// - **A shot** (`Shot`): who fires, the view's axes, the muzzle and the damage power's
//   multiplier, taken once. Every hit of the shot pushes along the same forward vector, which
//   the damage makes unit length in place.
// - **The lines.** The gauntlet reaches a body or nothing. A bullet's end is thrown by the
//   game's random numbers, and its end is told as flesh or as a wall. The shotgun's blast is one
//   event carrying a seed; its eleven pellets are the lines every client draws from that seed,
//   and the blast counts as one hit at most. The lightning hurts what its line ends on. The rail
//   goes through up to four bodies (each taken out of the space until the line is done) and
//   every second hit in a row is rewarded.
// - **A missile** is launched as its row says and flies by its trajectory. A frame sweeps it
//   from where it was to where the trajectory puts it (its owner let through): a surface that
//   takes no mark swallows it, something that takes no damage bounces one that bounces, and
//   anything else ends it: the one it hit takes its damage, everyone else in reach its blast.
//   Left alone, it goes off when its time is up. An ended missile stays as its explosion's
//   event and is removed once clients were told.
// - **The grapple's hook** is a missile that stays where it lands (on a player: at his middle,
//   once) and tells its owner's move where to pull.
// - **Accuracy**: a shot counts once when fired (not the gauntlet's, nor the hook's) and a hit
//   once when it hurts a living player of another side.
//
// ge:summary Quake III Arena's weapons fired in a match and its missiles flown, bounced, burst
// ge:keywords q3 q3-weapons fire-weapon gauntlet bullet shotgun pellets railgun impressive
// ge:keywords lightning missile launch run-missile impact bounce explode splash grapple hook
// ge:keywords accuracy-hit quad muzzle rail-trail
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>

#include "shooters_edge/q1/defs/q1_arms.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kTrailBeside = 4, kTrailBelow = -1;  // a rail's trail starts nearer the drawn gun
constexpr int32_t kNoMark = 255;                     // a rail's end that leaves no explosion
constexpr float kPlayerTop = 32;                     // a standing player's box over his place
constexpr std::string_view kMissileNames[gc::kQ3TeamArenaWeaponCount] = {
    "", "", "", "", "grenade", "rocket", "", "", "plasma", "bfg", "hook", "nail", "prox mine", ""};

bool takes_mark(const gc::Q3Trace& hit) { return !(hit.surface_flags & gc::kQ3SurfNoImpact); }
bool is_flesh(const Q3Ent& e) { return e.take_damage && e.is_client; }
sh::Vec3f middle_of(const Q3Ent& e) { return e.r.origin + (e.r.mins + e.r.maxs) * 0.5f; }

struct Shot {
  Q3Game& g;
  Q3Ent& by;
  Q3Client& c;
  sh::ViewAxes aim;
  sh::Vec3f muzzle;
  bool quad = false;
  float harm = 1;  // the damage power's, doubled by Team Arena's doubler
  // Whose rules its lines are tested by: the game's own unless the weapon is another game's.
  const sh::HitRules* hits = &sh::kQ3Hits;

  int32_t me() const { return by.s.number; }
  // A damage under the damage power, cut to a whole number.
  int32_t hurts(int32_t base) const {
    return harm != 1 ? static_cast<int32_t>(static_cast<float>(base) * harm) : base;
  }
  gc::Q3Trace line(sh::Vec3f end) const { return q3_shot_trace(g, *hits, muzzle, end, me()); }
  gc::Q3Trace reach(float far) const { return line(sh::mad(muzzle, far, aim.forward)); }
  void hurt(Q3Ent& target, const sh::Vec3f& at, int32_t damage, int32_t means, int32_t knock = -1) {
    q3_damage(g, target,
              {.damage = damage,
               .means = means,
               .inflictor = me(),
               .attacker = me(),
               .dir = &aim.forward,
               .point = &at,
               .hits = hits,
               .knock = knock});
  }
  // A hit on a living player of another side, counted.
  void count_hit(const Q3Ent& target) { c.accuracy_hits += q3_counts_as_hit(g, target, me()); }
};

Shot take_aim(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  const sh::ViewAxes aim = gc::q3_view_axes(c.ps.view_angles);
  const sh::Vec3f muzzle = gc::q3_muzzle(gc::q3_vec(e.s.pos.base), c.ps.view_height, aim.forward);
  const bool quad = c.ps.powerups[gc::kQ3PowerQuad] != 0;
  const bool doubler =
      gc::q3_persistent_of(c.ps.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerDoubler;
  const float harm = (quad ? g.set.quad_factor : 1) * (doubler ? 2.0f : 1.0f);
  return {g, e, c, aim, muzzle, quad, harm};
}

// An event of its own where a line ended, facing off what it hit.
Q3Ent& mark(Q3Game& g, const gc::Q3Trace& hit, int32_t event) {
  Q3Ent& told = q3_temp_entity(g, hit.end, event);
  told.s.event_parm = q3_dir_byte(hit.normal);
  return told;
}

// The same on a player: his client bleeds by the weapon that did it.
void mark_flesh(Shot& shot, const gc::Q3Trace& hit, const Q3Ent& target) {
  Q3Ent& told = mark(shot.g, hit, gc::kQ3EvMissileHit);
  told.s.weapon = shot.by.s.weapon;
  told.s.other_entity = target.s.number;
}

void fire_bullet(Shot& shot, const gc::Q3Arm& arm) {
  Q3Game& g = shot.g;
  const bool team_match = g.set.game_type == gc::kQ3GameTeam;
  gc::Q3Trace hit = shot.line(gc::q3_bullet_end(shot.muzzle, shot.aim, arm.spread, g.rand));
  if (!takes_mark(hit)) return;
  Q3Ent& target = g.ents[hit.entity];
  hit.end = gc::q3_snap_towards(hit.end, shot.muzzle);
  const bool flesh = is_flesh(target);
  Q3Ent& told =
      q3_temp_entity(g, hit.end, flesh ? gc::kQ3EvBulletHitFlesh : gc::kQ3EvBulletHitWall);
  told.s.other_entity = shot.me();
  told.s.event_parm = flesh ? target.s.number : q3_dir_byte(hit.normal);
  if (!target.take_damage) return;
  shot.count_hit(target);
  shot.hurt(target, hit.end, shot.hurts(team_match ? arm.damage_team : arm.damage), arm.means);
}

void fire_pellets(Shot& shot, const gc::Q3Arm& arm) {
  Q3Game& g = shot.g;
  const sh::Vec3f event_aim = gc::q3_shot_event_aim(shot.aim.forward);
  const int32_t seed = g.rand.next() & 255;
  Q3Ent& blast = q3_temp_entity(g, shot.muzzle, gc::kQ3EvShotgun);
  blast.s.other_entity = shot.me();
  blast.s.event_parm = seed;
  gc::q3_put(blast.s.origin2, event_aim);

  // A pellet that hurts counts when the one it hurt still lives: the first that does is the
  // shot's one hit, counted there and then (a later pellet's kill tells the scores with it).
  bool counted = false;
  for (const sh::Vec3f& end : gc::q3_pellet_ends(shot.muzzle, event_aim, seed)) {
    const gc::Q3Trace hit = shot.line(end);
    Q3Ent& target = g.ents[hit.entity];
    if (!takes_mark(hit) || !target.take_damage) continue;
    shot.hurt(target, hit.end, shot.hurts(arm.damage), arm.means);
    if (counted || !q3_counts_as_hit(g, target, shot.me())) continue;
    counted = true;
    ++shot.c.accuracy_hits;
  }
}

void fire_beam(Shot& shot, const gc::Q3Arm& arm) {
  const gc::Q3Trace hit = shot.reach(arm.reach);
  if (hit.entity == gc::kQ3EntityNone) return;
  Q3Ent& target = shot.g.ents[hit.entity];
  if (target.take_damage) shot.hurt(target, hit.end, shot.hurts(arm.damage), arm.means);
  if (is_flesh(target)) {
    mark_flesh(shot, hit, target);
    shot.count_hit(target);
  } else if (takes_mark(hit)) {
    mark(shot.g, hit, gc::kQ3EvMissileMiss);
  }
}

// Two rail hits in a row (a shot through two bodies is two) are rewarded; a miss starts over.
void reward_rail(Shot& shot, int hits) {
  int32_t& run = shot.c.accurate_count;
  if (!hits) {
    run = 0;
    return;
  }
  ++shot.c.accuracy_hits;
  run += hits;
  if (run < 2) return;
  run -= 2;
  q3_award(shot.g, shot.c, gc::kQ3EfAwardImpressive, gc::kQ3PersImpressive);
}

void fire_rail(Shot& shot, const gc::Q3Arm& arm, int32_t knock = -1) {
  Q3Game& g = shot.g;
  const sh::Vec3f far = sh::mad(shot.muzzle, arm.reach, shot.aim.forward);
  const sh::Vec3f seen_from =
      sh::mad(sh::mad(shot.muzzle, kTrailBeside, shot.aim.right), kTrailBelow, shot.aim.up);
  int32_t passed[gc::kQ3RailMaxHits];
  int through = 0, hits = 0;
  gc::Q3Trace hit;
  while (through < gc::kQ3RailMaxHits) {
    hit = shot.line(far);
    if (hit.entity >= gc::kQ3EntityWorld) break;
    Q3Ent& target = g.ents[hit.entity];
    if (target.take_damage) {
      hits += q3_counts_as_hit(g, target, shot.me());
      shot.hurt(target, hit.end, shot.hurts(arm.damage), arm.means, knock);
    }
    if (hit.contents & gc::kQ3Solid) break;
    passed[through++] = hit.entity;
    q3_unlink(g.space, target);
  }
  for (const int32_t n : std::span(passed).first(static_cast<size_t>(through)))
    q3_link(g.space, g.ents[n]);

  Q3Ent& trail = q3_temp_entity(g, gc::q3_snap_towards(hit.end, shot.muzzle), gc::kQ3EvRailTrail);
  trail.s.event_parm = takes_mark(hit) ? q3_dir_byte(hit.normal) : kNoMark;
  trail.s.client = shot.by.s.client;  // whose colours the trail wears
  gc::q3_put(trail.s.origin2, seen_from);
  reward_rail(shot, hits);
}

// A missile of `weapon` on `path`, `owner`'s, by the numbers of `row`.
Q3Ent& launch(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path,
              const gc::Q3Missile& row) {
  const bool hook = weapon == gc::kQ3GrapplingHook;
  Q3Ent& m = q3_spawn(g);
  m.class_name = kMissileNames[weapon];
  m.clip_mask = gc::kQ3MaskShot;
  m.parent = m.r.owner = owner.s.number;
  m.r.origin = gc::q3_vec(path.base);
  m.r.sv_flags = kQ3SvUseCurrentOrigin;
  m.think = hook ? Q3Think::weapon_hook : Q3Think::missile_explode;
  m.next_think = g.level.time + row.life_ms;
  m.means = row.means;
  if (!hook) {
    m.damage = row.damage;
    m.splash_damage = row.blast;
    m.splash_radius = row.radius;
    m.splash_means = row.blast_means;
  }
  gc::Q3EntityState& s = m.s;
  s.pos = path;
  s.weapon = weapon;
  s.type = gc::kQ3KindMissile;
  if (row.bounces) s.flags = gc::kQ3EfBounceHalf;
  return m;
}

Q3Ent& launch(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path) {
  return launch(g, owner, weapon, path, gc::q3_missile(weapon));
}

void fire_missile(Shot& shot, int32_t weapon) {
  const gc::Q3Trajectory path =
      gc::q3_launch(weapon, shot.muzzle, shot.aim.forward, shot.g.level.time);
  Q3Ent& m = launch(shot.g, shot.by, weapon, path);
  for (int32_t* harm : {&m.damage, &m.splash_damage}) *harm = shot.hurts(*harm);
}

// The hook is thrown once a press, and only while none is out.
void fire_hook(Shot& shot) {
  Q3Client& c = shot.c;
  if (!std::exchange(c.fire_held, true) && c.hook < 0) {
    const int32_t weapon = gc::kQ3GrapplingHook;
    Q3Ent& hook = launch(shot.g, shot.by, weapon,
                         gc::q3_throw(weapon, shot.muzzle, shot.aim.forward, shot.g.level.time));
    hook.s.other_entity = shot.me();  // whose beam a client draws to it
    c.hook = hook.s.number;
  }
}

// THE END OF A FLIGHT.

void credit_owner(Q3Game& g, const Q3Ent& m) {
  if (Q3Client* owner = q3_player(g, m.r.owner)) ++owner->accuracy_hits;
}

// The hit set a missile lands and bursts by: its weapon's, the game's own unless it was brought.
const sh::HitRules* set_of(const Q3Ent& m) { return m.hits != nullptr ? m.hits : &sh::kQ3Hits; }

// The BFG ball's burst at `at`: every player within its reach that it and its owner can both
// see, the owner spared, takes its strength less by the root of the distance's share of the
// reach, pushed by none of it. True when it hurt someone the owner's hits count on.
constexpr float kQ2BallReach = 1000;
bool ball_burst(Q3Game& g, const Q3Ent& m, sh::Vec3f at) {
  const sh::HitRules& hits = *set_of(m);
  const Q3Ent* owner = m.parent >= 0 ? &g.ents[m.parent] : nullptr;
  bool counted = false;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    Q3Ent& t = g.ents[n];
    if (n == m.parent || !t.take_damage || !t.is_client || t.health <= 0) continue;
    sh::Vec3f away = t.r.origin - at;
    const float d = sh::length(away);
    if (d > kQ2BallReach || !q3_can_damage(g, t, at, hits)) continue;
    if (owner != nullptr && !q3_can_damage(g, t, owner->r.origin, hits)) continue;
    const auto points =
        static_cast<int32_t>(static_cast<float>(m.damage) * (1 - sh::root_of(d / kQ2BallReach)));
    if (points <= 0) continue;
    counted |= q3_counts_as_hit(g, t, m.parent);
    q3_damage(g, t,
              {.damage = points,
               .means = m.means,
               .inflictor = m.s.number,
               .attacker = m.parent,
               .dir = &away,
               .point = &t.r.origin,
               .hits = &hits,
               .knock = 0});
  }
  return counted;
}

// A missile becomes its explosion at `at`, to go once clients were told, and its blast hurts
// all in reach but `spared`. True when the blast hurt someone the owner's hits count on.
bool burst(Q3Game& g, Q3Ent& m, sh::Vec3f at, int32_t spared) {
  m.free_after_event = true;
  m.s.type = gc::kQ3KindGeneral;
  q3_set_origin(m, at);
  const bool counted =
      m.splash_damage && q3_radius_damage(g, {.origin = at,
                                              .damage = static_cast<float>(m.splash_damage),
                                              .radius = static_cast<float>(m.splash_radius),
                                              .attacker = m.parent,
                                              .ignore = spared,
                                              .means = m.splash_means,
                                              .hits = set_of(m)});
  const bool burst_counted = m.lasers_at != 0 && ball_burst(g, m, at);
  q3_link(g.space, m);
  return counted || burst_counted;
}

// The BFG ball's lasers, a blow every tenth of a second: each player within their reach whom
// the line from the ball meets first, the owner spared, takes a light blow that pushes not.
constexpr int32_t kQ2LaserMs = 100;
constexpr int32_t kQ2BallLifeMs = 20000;  // it flies 20 s before it goes off
void ball_lasers(Q3Game& g, Q3Ent& m) {
  m.lasers_at += kQ2LaserMs;
  const sh::HitRules& hits = *set_of(m);
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    Q3Ent& t = g.ents[n];
    if (n == m.parent || !t.take_damage || !t.is_client || t.health <= 0) continue;
    sh::Vec3f c = middle_of(t);
    sh::Vec3f way = c - m.r.origin;
    if (sh::length(way) > gc::kQ2BfgLaserReach) continue;
    if (q3_shot_trace(g, hits, m.r.origin, c, m.r.owner).entity != n) continue;
    q3_damage(g, t,
              {.damage = gc::kQ2BfgLaserDm,
               .means = m.means,
               .inflictor = m.s.number,
               .attacker = m.parent,
               .dir = &way,
               .point = &c,
               .hits = &hits,
               .knock = 0});
  }
}

// Its time is up in the air: it goes off where it is, facing up.
void time_out(Q3Game& g, Q3Ent& m) {
  q3_add_event(g, m, gc::kQ3EvMissileMiss, q3_dir_byte({0, 0, 1}));
  if (burst(g, m, gc::q3_whole(gc::q3_at(m.s.pos, g.level.time)), m.s.number)) credit_owner(g, m);
}

void rebound(Q3Game& g, Q3Ent& m, const gc::Q3Trace& hit) {
  const Q3Level& level = g.level;
  const bool keeps_part = m.s.flags & gc::kQ3EfBounceHalf;
  const int32_t touched = gc::q3_hit_ms(level.previous_time, level.time, hit.fraction);
  m.s.pos = m.other_bounce != nullptr
                ? gc::q3_other_bounce(m.s.pos, touched, level.time, m.r.origin, hit.normal,
                                      *m.other_bounce)
                : gc::q3_bounce(m.s.pos, touched, level.time, m.r.origin, hit.normal, keeps_part);
  m.r.origin = gc::q3_vec(m.s.pos.base);
  q3_add_event(g, m, gc::kQ3EvGrenadeBounce, 0);
}

// The hook stays where it landed (on a player: at his middle, cut toward where it came from a
// second time) and its owner is pulled there; a puff of its own tells the landing.
void land_hook(Q3Game& g, Q3Ent& hook, const gc::Q3Trace& hit, const Q3Ent& other) {
  const sh::Vec3f from = gc::q3_vec(hook.s.pos.base);
  const bool caught = is_flesh(other);
  Q3Ent& puff = q3_spawn(g);
  puff.free_after_event = true;
  q3_add_event(g, puff, caught ? gc::kQ3EvMissileHit : gc::kQ3EvMissileMiss,
               q3_dir_byte(hit.normal));
  if (caught) puff.s.other_entity = other.s.number;
  hook.enemy = caught ? other.s.number : -1;
  const sh::Vec3f rough = caught ? gc::q3_snap_towards(middle_of(other), from) : hit.end;
  const sh::Vec3f at = gc::q3_snap_towards(rough, from);
  for (Q3Ent* stays : {&hook, &puff}) q3_set_origin(*stays, at);
  hook.s.type = gc::kQ3KindGrapple;
  hook.next_think = g.level.time + kQ3FrameMs;

  gc::Q3PlayerState& pulled = g.clients[hook.parent].ps;
  pulled.move_flags |= gc::kQ3MfGrapplePull;
  gc::q3_put(pulled.grapple_point, at);
  for (Q3Ent* stays : {&hook, &puff}) q3_link(g.space, *stays);
}

// A missile met something on its way.
void strike(Q3Game& g, Q3Ent& m, gc::Q3Trace hit) {
  Q3Ent& other = g.ents[hit.entity];
  const int32_t bouncy = m.s.flags & (gc::kQ3EfBounce | gc::kQ3EfBounceHalf);
  if (bouncy && !other.take_damage) return rebound(g, m, hit);

  bool counted = false;
  if (m.damage && other.take_damage) {
    counted = q3_counts_as_hit(g, other, m.r.owner);
    if (counted) credit_owner(g, m);
    sh::Vec3f way = gc::q3_rate_at(m.s.pos, g.level.time);
    if (sh::dot(way, way) == 0) way.z = 1;  // a grenade at rest, stepped on
    const sh::Vec3f at = gc::q3_vec(m.s.origin);
    q3_damage(g, other,
              {.damage = m.damage,
               .means = m.means,
               .inflictor = m.s.number,
               .attacker = m.r.owner,
               .dir = &way,
               .point = &at,
               .hits = set_of(m),
               .knock = m.knock});
  }
  if (m.s.weapon == gc::kQ3GrapplingHook) return land_hook(g, m, hit, other);
  if (m.s.weapon == gc::kQ3ProxLauncher) return q3_mine_land(g, m, hit, other);

  const int32_t facing = q3_dir_byte(hit.normal);
  if (is_flesh(other)) {
    m.s.other_entity = other.s.number;
    q3_add_event(g, m, gc::kQ3EvMissileHit, facing);
  } else {
    const bool metal = hit.surface_flags & gc::kQ3SurfMetalSteps;
    q3_add_event(g, m, metal ? gc::kQ3EvMissileMissMetal : gc::kQ3EvMissileMiss, facing);
  }
  const sh::Vec3f at = gc::q3_snap_towards(hit.end, gc::q3_vec(m.s.pos.base));
  // One with no damage of its own (another game's grenade) bursts on the one it met too.
  if (burst(g, m, at, m.damage ? hit.entity : m.s.number) && !counted) credit_owner(g, m);
}

// ANOTHER GAME'S WEAPONS (q3_worn_arms.hpp): a slot's row fired by its kind, its lines and
// blasts by the set the weapons bring (`shot.hits`).

// A flight from `from` at `rate` a second, starting now.
gc::Q3Trajectory flight(const Shot& shot, sh::Vec3f from, sh::Vec3f rate, bool falls) {
  gc::Q3Trajectory path{};
  path.kind = falls ? gc::kQ3TrGravity : gc::kQ3TrLinear;
  path.time = shot.g.level.time;
  gc::q3_put(path.base, from);
  gc::q3_put(path.delta, gc::q3_whole(rate));
  return path;
}

// A missile launched on `path` with the row's numbers: it looks and is told as `look`'s own
// (the slot's, or the plasma ball for a slot that throws nothing), and flies, lands and bursts by
// the worn set.
Q3Ent& launch_worn(Shot& shot, int32_t look, const gc::Q3Trajectory& path, gc::Q3Missile row) {
  const gc::Q3Missile own = gc::q3_missile(look);
  const int32_t held = shot.by.s.weapon;
  row.means = look == held ? own.means : gc::q3_arm(held).means;
  row.blast_means = own.blast_means;
  row.damage = shot.hurts(row.damage);
  row.blast = shot.hurts(row.blast);
  Q3Ent& m = launch(shot.g, shot.by, look, path, row);
  m.hits = shot.hits;
  return m;
}

// A cut along the aim: what stands within `reach` takes the row's damage.
void worn_cut(Shot& shot, const profiles::WeaponRow& row, int32_t means) {
  const gc::Q3Trace hit = shot.reach(row.reach);
  if (hit.entity >= gc::kQ3EntityWorld || !takes_mark(hit)) return;
  Q3Ent& target = shot.g.ents[hit.entity];
  if (!target.take_damage) return;
  if (is_flesh(target)) mark_flesh(shot, hit, target);
  shot.hurt(target, hit.end, shot.hurts(static_cast<int32_t>(row.damage)), means);
}

// Lines thrown round an aim by the game's random numbers, two draws each: `across` and `up` are
// shares of the forward line. `one_blow`: a player's pellets land as one blow (else each is its
// own, pushing by `knock`); a wall is marked where each lands.
struct Spray {
  int count = 1;
  float across = 0, up = 0;
  float reach = 0;
  int32_t each = 0;
  int32_t knock = -1;
  bool one_blow = true;
};
void worn_pellets(Shot& shot, const sh::ViewAxes& aim, const Spray& spray, int32_t means) {
  Q3Game& g = shot.g;
  int32_t summed[gc::kQ3MaxClients] = {};
  sh::Vec3f met_at[gc::kQ3MaxClients];
  bool counted = false;
  const auto count_once = [&](const Q3Ent& target) {
    if (counted || !q3_counts_as_hit(g, target, shot.me())) return;
    counted = true;
    ++shot.c.accuracy_hits;
  };
  for (int i = 0; i < spray.count; ++i) {
    const float aside = g.rand.spread() * spray.across;
    const float over = g.rand.spread() * spray.up;
    const sh::Vec3f way = sh::mad(sh::mad(aim.forward, aside, aim.right), over, aim.up);
    gc::Q3Trace hit = shot.line(sh::mad(shot.muzzle, spray.reach, way));
    if (hit.fraction >= 1 || !takes_mark(hit)) continue;
    Q3Ent& target = g.ents[hit.entity];
    if (is_flesh(target) && spray.one_blow) {
      summed[hit.entity] += spray.each;
      met_at[hit.entity] = hit.end;
    } else if (target.take_damage) {
      count_once(target);
      shot.hurt(target, hit.end, spray.each, means, spray.knock);
    } else {
      hit.end = gc::q3_snap_towards(hit.end, shot.muzzle);
      Q3Ent& told = q3_temp_entity(g, hit.end, gc::kQ3EvBulletHitWall);
      told.s.other_entity = shot.me();
      told.s.event_parm = q3_dir_byte(hit.normal);
    }
  }
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (summed[n] == 0) continue;
    Q3Ent& target = g.ents[n];
    count_once(target);
    shot.hurt(target, met_at[n], summed[n], means);
  }
}

// The beam: the row's damage to each thing on a middle line and one 16 units to each side of it,
// once each, and the mark of the middle line.
void worn_beam(Shot& shot, const profiles::WeaponRow& row, int32_t means) {
  const gc::Q3Trace middle = shot.reach(row.reach);
  const sh::Vec3f side = shot.aim.right * 16.0f;
  const sh::Vec3f far = sh::mad(shot.muzzle, row.reach, shot.aim.forward);
  int32_t met[3] = {gc::kQ3EntityNone, gc::kQ3EntityNone, gc::kQ3EntityNone};
  for (int i = 0; i < 3; ++i) {
    const sh::Vec3f off = i == 0 ? sh::Vec3f{} : i == 1 ? side : side * -1.0f;
    const gc::Q3Trace hit =
        i == 0 ? middle
               : q3_shot_trace(shot.g, *shot.hits, shot.muzzle + off, far + off, shot.me());
    if (hit.entity >= gc::kQ3EntityWorld || hit.entity == met[0] || hit.entity == met[1]) continue;
    Q3Ent& target = shot.g.ents[hit.entity];
    if (!target.take_damage) continue;
    met[i] = hit.entity;
    shot.hurt(target, hit.end, shot.hurts(static_cast<int32_t>(row.damage)), means);
    if (is_flesh(target)) shot.count_hit(target);
  }
  if (middle.entity == gc::kQ3EntityNone) return;
  const Q3Ent& ended_on = shot.g.ents[middle.entity];
  if (is_flesh(ended_on))
    mark_flesh(shot, middle, ended_on);
  else if (takes_mark(middle))
    mark(shot.g, middle, gc::kQ3EvMissileMiss);
}

// QUAKE II'S, by its own numbers (q2/defs/q2_arms.hpp): a line hit pushes by the weapon's
// knockback, a bolt by its 1 and a rocket's own hit not at all.

constexpr float kQ2Across = gc::kQ2BulletSpreadH / gc::kQ2ShotRange;
constexpr float kQ2Up = gc::kQ2BulletSpreadV / gc::kQ2ShotRange;
constexpr float kQ2SuperAcross = gc::kQ2SuperSpreadH / gc::kQ2ShotRange;
constexpr float kQ2SuperUp = gc::kQ2SuperSpreadV / gc::kQ2ShotRange;
// THE CHAINGUN'S HAND, a step each tenth of a second by Quake II's own fire frames
// (`q2_fire_frame`): a bullet a step, two from its sixth step, three from its eleventh, round its
// last seven steps while attack is held. Let go before its eleventh step, it fires on to it; let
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

void fire_worn_q2(Shot& shot, const profiles::WeaponRow& row, int32_t weapon, bool whole) {
  Q3Game& g = shot.g;
  const gc::Q2ArmId id = q3_worn_q2_id(row);
  const gc::Q2Arm& arm = gc::q2_arm(id);
  const int32_t means = gc::q3_arm(weapon).means;
  const int32_t each = shot.hurts(arm.damage_dm);
  switch (id) {
    case gc::Q2ArmId::blaster:
    case gc::Q2ArmId::hyperblaster: {
      gc::Q3Missile bolt{};
      bolt.damage = arm.damage_dm;
      bolt.life_ms = static_cast<int32_t>(gc::kQ2BoltLife * 1000);
      launch_worn(shot, gc::kQ3PlasmaGun,
                  flight(shot, shot.muzzle, shot.aim.forward * gc::kQ2BoltSpeed, false), bolt)
          .knock = arm.kick;
      return;
    }
    case gc::Q2ArmId::super_shotgun: {
      const Spray half{.count = gc::kQ2SuperHalfPellets,
                       .across = kQ2SuperAcross,
                       .up = kQ2SuperUp,
                       .reach = gc::kQ2ShotRange,
                       .each = each,
                       .knock = arm.kick,
                       .one_blow = false};
      // Its last shell alone is one half, straight ahead.
      if (!whole) return worn_pellets(shot, shot.aim, half, means);
      for (const float turn : {-gc::kQ2SuperTurn, gc::kQ2SuperTurn}) {
        const float* view = shot.c.ps.view_angles;
        const float turned[3] = {view[0], view[1] + turn, view[2]};
        worn_pellets(shot, gc::q3_view_axes(turned), half, means);
      }
      return;
    }
    case gc::Q2ArmId::machinegun:
    case gc::Q2ArmId::chaingun: {
      const int count = id == gc::Q2ArmId::chaingun ? chain_step(shot, weapon, true) : 1;
      if (count == 0) return;
      return worn_pellets(shot, shot.aim,
                          {.count = count,
                           .across = kQ2Across,
                           .up = kQ2Up,
                           .reach = gc::kQ2ShotRange,
                           .each = each,
                           .knock = arm.kick,
                           .one_blow = false},
                          means);
    }
    case gc::Q2ArmId::grenade_launcher: {
      const float over = g.rand.spread() * gc::kQ2GrenadeScatter;
      const float aside = g.rand.spread() * gc::kQ2GrenadeScatter;
      const sh::Vec3f rate = sh::mad(
          sh::mad(shot.aim.forward * gc::kQ2GrenadeSpeed, gc::kQ2GrenadeLift + over, shot.aim.up),
          aside, shot.aim.right);
      gc::Q3Missile grenade{};
      grenade.blast = arm.damage_dm;
      grenade.radius = static_cast<int32_t>(gc::kQ2GrenadeRadius);
      grenade.life_ms = static_cast<int32_t>(gc::kQ2GrenadeFuse * 1000);
      grenade.bounces = true;
      launch_worn(shot, weapon, flight(shot, shot.muzzle, rate, true), grenade).other_bounce =
          &shot.g.set.wear->bounce;
      return;
    }
    case gc::Q2ArmId::rocket_launcher: {
      gc::Q3Missile rocket{};
      const auto extra = static_cast<int32_t>(g.rand.unit() * (gc::kQ2RocketExtra + 1));
      rocket.damage = arm.damage_dm + std::min<int32_t>(extra, gc::kQ2RocketExtra);
      rocket.blast = gc::kQ2RocketSplash;
      rocket.radius = static_cast<int32_t>(gc::kQ2RocketRadius);
      rocket.life_ms = static_cast<int32_t>(gc::kQ2RocketLife * 1000);
      launch_worn(shot, weapon,
                  flight(shot, shot.muzzle, shot.aim.forward * gc::kQ2RocketSpeed, false), rocket)
          .knock = arm.kick;
      return;
    }
    case gc::Q2ArmId::bfg:  // the ball leaves its charge after the hand's frames up to its fire
      shot.c.worn_ball_at =
          shot.c.ps.command_time + (arm.frames.fire_from - arm.frames.last_activate - 1) * 100;
      return;
    case gc::Q2ArmId::railgun: {
      gc::Q3Arm rail = gc::q3_arm(weapon);
      rail.damage = arm.damage_dm;
      rail.reach = gc::kQ2ShotRange;
      return fire_rail(shot, rail, gc::kQ2RailKickDm);
    }
    default:
      return;
  }
}

// A beam fired with the firer's head under water lets every cell go at once round him: the row's
// discharge a cell, reaching and falling off by the worn set, the firer in it too.
void worn_discharge(Shot& shot, const profiles::WeaponRow& row, int32_t weapon) {
  int32_t& cells = shot.c.ps.ammo[weapon];
  const int32_t let_go = cells + shot.c.worn_spent;
  cells = 0;
  q3_radius_damage(shot.g, {.origin = gc::q3_vec(shot.by.s.pos.base),
                            .damage = static_cast<float>(shot.hurts(
                                static_cast<int32_t>(row.splash * static_cast<float>(let_go)))),
                            .attacker = shot.me(),
                            .means = gc::q3_arm(weapon).means,
                            .hits = shot.hits});
}

void fire_worn(Shot& shot, const profiles::WeaponRow& row, int32_t weapon) {
  using profiles::Fire;
  Q3Game& g = shot.g;
  const int32_t means = gc::q3_arm(weapon).means;
  // A shot that takes two rounds fired on the last one is the lighter weapon's.
  const bool whole = !(row.cost > 1 && shot.c.worn_spent == 1);
  switch (row.fire) {
    case Fire::melee:
      return worn_cut(shot, row, means);
    case Fire::pellets: {
      const bool super = whole && row.count > gc::kQ1ShotgunPellets;
      return worn_pellets(shot, shot.aim,
                          {.count = super ? gc::kQ1SuperPellets : gc::kQ1ShotgunPellets,
                           .across = super ? gc::kQ1SuperAcross : gc::kQ1ShotgunAcross,
                           .up = super ? gc::kQ1SuperUp : gc::kQ1ShotgunUp,
                           .reach = gc::kQ1PelletReach,
                           .each = shot.hurts(static_cast<int32_t>(gc::kQ1PelletDamage))},
                          means);
    }
    case Fire::spike: {
      const bool heavy = whole && row.damage > gc::kQ1SpikeDamage;
      sh::Vec3f from = shot.muzzle;
      if (!heavy) {  // the nailgun's barrels, right then left
        from = sh::mad(from, shot.c.worn_left_barrel ? -gc::kQ1NailSide : gc::kQ1NailSide,
                       shot.aim.right);
        shot.c.worn_left_barrel = !shot.c.worn_left_barrel;
      }
      gc::Q3Missile nail{};
      nail.damage = static_cast<int32_t>(heavy ? gc::kQ1SuperSpikeDamage : gc::kQ1SpikeDamage);
      nail.life_ms = static_cast<int32_t>(gc::kQ1SpikeLife * 1000);
      launch_worn(shot, weapon, flight(shot, from, shot.aim.forward * gc::kQ1SpikeSpeed, false),
                  nail);
      return;
    }
    case Fire::grenade: {
      // Thrown up as well as ahead, scattered a little unless the aim is level.
      sh::Vec3f rate = shot.aim.forward * gc::kQ1GrenadeSpeed;
      if (shot.c.ps.view_angles[0] != 0) {
        const float aside = g.rand.spread() * gc::kQ1GrenadeScatter;
        const float over = g.rand.spread() * gc::kQ1GrenadeScatter;
        rate =
            sh::mad(sh::mad(rate, gc::kQ1GrenadeLift + over, shot.aim.up), aside, shot.aim.right);
      } else {
        rate.z = gc::kQ1GrenadeLift;
      }
      gc::Q3Missile grenade{};
      grenade.blast = static_cast<int32_t>(gc::kQ1GrenadeSplash);
      grenade.radius = grenade.blast + kQ3WornQ1BlastReach;
      grenade.life_ms = static_cast<int32_t>(gc::kQ1GrenadeFuse * 1000);
      grenade.bounces = true;
      launch_worn(shot, weapon, flight(shot, shot.muzzle, rate, true), grenade).other_bounce =
          &shot.g.set.wear->bounce;
      return;
    }
    case Fire::rocket: {
      gc::Q3Missile rocket{};
      rocket.damage =
          static_cast<int32_t>(gc::kQ1RocketHit + g.rand.unit() * gc::kQ1RocketHitExtra);
      rocket.blast = static_cast<int32_t>(gc::kQ1RocketSplash);
      rocket.radius = rocket.blast + kQ3WornQ1BlastReach;
      rocket.life_ms = static_cast<int32_t>(gc::kQ1RocketLife * 1000);
      launch_worn(shot, weapon,
                  flight(shot, shot.muzzle, shot.aim.forward * gc::kQ1RocketSpeed, false), rocket);
      return;
    }
    case Fire::beam:
      if (row.splash > 0 && shot.by.water_level > 1) return worn_discharge(shot, row, weapon);
      return worn_beam(shot, row, means);
    default:
      if (profiles::fire_is_q2(row.fire)) fire_worn_q2(shot, row, weapon, whole);
      return;
  }
}

}  // namespace

bool q3_counts_as_hit(const Q3Game& g, const Q3Ent& target, int32_t attacker) {
  if (attacker < 0 || !is_flesh(target)) return false;
  const Q3Ent& by = g.ents[attacker];
  if (!by.is_client || &by == &target) return false;
  const bool alive = g.client_of(target).ps.stats[gc::kQ3StatHealth] > 0;
  return alive && !q3_same_team(g, target, by);
}

gc::Q3Trace q3_shot_trace(Q3Game& g, const sh::HitRules& hits, sh::Vec3f start, sh::Vec3f end,
                          int32_t pass) {
  const auto own = [&] {
    return q3_trace(g.space, g.ents, start, {}, {}, end, pass, gc::kQ3MaskShot);
  };
  if (&hits == &sh::kQ3Hits) return own();
  // The living players stand aside while the game's own trace finds what else the line meets;
  // then each is met in the set's box, and the nearest of all is the line's end.
  int32_t aside[gc::kQ3MaxClients];
  int count = 0;
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    Q3Ent& e = g.ents[n];
    if (n == pass || !e.in_use || !e.r.linked || !is_flesh(e) || e.health <= 0) continue;
    aside[count++] = n;
    q3_unlink(g.space, e);
  }
  gc::Q3Trace best = own();
  for (const int32_t n : std::span(aside).first(static_cast<size_t>(count))) {
    Q3Ent& e = g.ents[n];
    q3_link(g.space, e);
    const bool ducked = e.r.maxs.z < kPlayerTop;
    const sh::ShotMeet met =
        sh::shot_meets(hits, start, end, sh::shot_box(hits, e.r.origin, ducked, e.r.maxs.z));
    if (met.fraction >= best.fraction) continue;
    best = {};
    best.fraction = met.fraction;
    best.normal = met.normal;
    best.contents = gc::kQ3Body;
    best.entity = n;
  }
  best.end = start + (end - start) * best.fraction;
  return best;
}

bool q3_check_gauntlet_attack(Q3Game& g, Q3Ent& e) {
  const gc::Q3Arm& fist = gc::q3_arm(gc::kQ3Gauntlet);
  Shot shot = take_aim(g, e);
  const gc::Q3Trace hit = shot.reach(fist.reach);
  Q3Ent& target = g.ents[hit.entity];
  if (!takes_mark(hit) || !target.take_damage) return false;
  if (target.is_client) mark_flesh(shot, hit, target);
  if (shot.quad) q3_add_event(g, e, gc::kQ3EvPowerupQuad, 0);
  shot.hurt(target, hit.end, shot.hurts(fist.damage), fist.means);
  return true;
}

void q3_fire_weapon(Q3Game& g, Q3Ent& e) {
  const int32_t weapon = e.s.weapon;
  const gc::Q3Arm& arm = gc::q3_arm(weapon);
  Shot shot = take_aim(g, e);
  const profiles::WeaponRow* worn =
      g.set.wear != nullptr && weapon >= 0 && weapon < gc::kQ3WeaponCount ? g.set.wear->arm[weapon]
                                                                          : nullptr;
  if (worn != nullptr) {
    if (worn->fire != profiles::Fire::melee) ++shot.c.accuracy_shots;
    shot.hits = g.set.wear->hits;
    return fire_worn(shot, *worn, weapon);
  }
  if (weapon != gc::kQ3Gauntlet && weapon != gc::kQ3GrapplingHook)
    shot.c.accuracy_shots += weapon == gc::kQ3Nailgun ? gc::kQ3NailCount : 1;
  const float harm = shot.harm;
  switch (arm.shot) {
    case gc::Q3Shot::bullet:
      return fire_bullet(shot, arm);
    case gc::Q3Shot::pellets:
      return fire_pellets(shot, arm);
    case gc::Q3Shot::beam:
      return fire_beam(shot, arm);
    case gc::Q3Shot::rail:
      return fire_rail(shot, arm);
    case gc::Q3Shot::missile:
      return fire_missile(shot, weapon);
    case gc::Q3Shot::hook:
      return fire_hook(shot);
    case gc::Q3Shot::nails:
      return q3_fire_nails(g, e, shot.muzzle, shot.aim, harm);
    case gc::Q3Shot::mine:
      return q3_fire_mine(g, e, shot.muzzle, shot.aim.forward, harm);
    case gc::Q3Shot::melee:  // the gauntlet hurts while it is held, not when it "fires"
    case gc::Q3Shot::none:
      return;
  }
}

Q3Ent& q3_launch_on(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path,
                    const gc::Q3Missile& row) {
  return launch(g, owner, weapon, path, row);
}

void q3_missile_time_out(Q3Game& g, Q3Ent& m) { time_out(g, m); }

Q3Ent& q3_launch_missile(Q3Game& g, Q3Ent& owner, int32_t weapon, sh::Vec3f start, sh::Vec3f aim) {
  return launch(g, owner, weapon, gc::q3_throw(weapon, start, aim, g.level.time));
}

void q3_weapon_hook_free(Q3Game& g, Q3Ent& hook) {
  Q3Client& owner = g.clients[hook.parent];
  owner.ps.move_flags &= ~gc::kQ3MfGrapplePull;
  owner.hook = -1;
  q3_free(g, hook);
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
    const gc::Q2Arm& arm = gc::q2_arm(gc::Q2ArmId::chaingun);
    worn_pellets(shot, shot.aim,
                 {.count = count,
                  .across = kQ2Across,
                  .up = kQ2Up,
                  .reach = gc::kQ2ShotRange,
                  .each = shot.hurts(arm.damage_dm),
                  .knock = arm.kick,
                  .one_blow = false},
                 gc::q3_arm(weapon).means);
  }
}

void q3_fire_charged(Q3Game& g, Q3Ent& e) {
  chain_burst(g, e);
  Q3Client& c = g.client_of(e);
  if (c.worn_ball_at == 0 || c.ps.command_time < c.worn_ball_at) return;
  c.worn_ball_at = 0;
  if (e.health <= 0 || g.set.wear == nullptr) return;  // dead while it charged: it never leaves
  Shot shot = take_aim(g, e);
  shot.hits = g.set.wear->hits;
  const gc::Q2Arm& arm = gc::q2_arm(gc::Q2ArmId::bfg);
  gc::Q3Missile ball{};
  ball.damage = arm.damage_dm;
  ball.blast = gc::kQ2BfgSplash;
  ball.radius = static_cast<int32_t>(gc::kQ2BfgRadius);
  ball.life_ms = kQ2BallLifeMs;
  Q3Ent& m = launch_worn(
      shot, gc::kQ3Bfg, flight(shot, shot.muzzle, shot.aim.forward * gc::kQ2BfgSpeed, false), ball);
  m.knock = 0;
  m.lasers_at = g.level.time + kQ2LaserMs;
}

void q3_run_missile(Q3Game& g, Q3Ent& m) {
  // Another game's missile meets a player in its own set's box.
  const auto sweep_to = [&](sh::Vec3f end) {
    if (m.hits != nullptr) return q3_shot_trace(g, *m.hits, m.r.origin, end, m.r.owner);
    return q3_trace(g.space, g.ents, m.r.origin, m.r.mins, m.r.maxs, end, q3_missile_pass(m),
                    m.clip_mask);
  };
  gc::Q3Trace hit = sweep_to(gc::q3_at(m.s.pos, g.level.time));
  if (hit.start_solid || hit.all_solid) {
    hit = sweep_to(m.r.origin);  // what it is stuck in
    hit.fraction = 0;
  } else {
    m.r.origin = hit.end;
  }
  q3_link(g.space, m);
  if (hit.fraction != 1) {
    if (!takes_mark(hit)) {
      // Swallowed: a hook's owner may throw another.
      if (Q3Client* owner = q3_player(g, m.parent); owner && owner->hook == m.s.number)
        owner->hook = -1;
      return q3_free(g, m);
    }
    strike(g, m, hit);
    if (m.s.type != gc::kQ3KindMissile) return;
  }
  q3_mine_left_owner(g, m);
  if (m.lasers_at != 0 && g.level.time >= m.lasers_at) ball_lasers(g, m);
  q3_run_think(g, m);
}

void q3_weapons_think(Q3Game& g, Q3Ent& e) {
  if (e.s.weapon == gc::kQ3ProxLauncher) return q3_mine_think(g, e);  // Team Arena's mines
  if (e.think == Q3Think::missile_explode) return time_out(g, e);
  // A hook still flying when its time is up is lost; a landed one follows whom it caught, once.
  if (e.s.type != gc::kQ3KindGrapple) return q3_weapon_hook_free(g, e);
  if (e.enemy >= 0) q3_set_origin(e, gc::q3_snap_towards(middle_of(g.ents[e.enemy]), e.r.origin));
  gc::q3_put(g.clients[e.parent].ps.grapple_point, e.r.origin);
}

}  // namespace shooters_edge::server
