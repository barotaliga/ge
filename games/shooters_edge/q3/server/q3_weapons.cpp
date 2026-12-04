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
#include <span>

#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kTrailBeside = 4, kTrailBelow = -1;  // a rail's trail starts nearer the drawn gun
constexpr int32_t kNoMark = 255;                     // a rail's end that leaves no explosion
constexpr float kPlayerTop = 32;                     // a standing player's box over his place
constexpr std::string_view kMissileNames[gc::kQ3WeaponCount] = {
    "", "", "", "", "grenade", "rocket", "", "", "plasma", "bfg", "hook"};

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
  // Whose rules its lines are tested by: the game's own unless the weapon is another game's.
  const sh::HitRules* hits = &sh::kQ3Hits;

  int32_t me() const { return by.s.number; }
  // A damage under the damage power, cut to a whole number.
  int32_t hurts(int32_t base) const {
    return quad ? static_cast<int32_t>(static_cast<float>(base) * g.set.quad_factor) : base;
  }
  gc::Q3Trace line(sh::Vec3f end) const { return q3_shot_trace(g, *hits, muzzle, end, me()); }
  gc::Q3Trace reach(float far) const { return line(sh::mad(muzzle, far, aim.forward)); }
  void hurt(Q3Ent& target, const sh::Vec3f& at, int32_t damage, int32_t means) {
    q3_damage(g, target,
              {.damage = damage,
               .means = means,
               .inflictor = me(),
               .attacker = me(),
               .dir = &aim.forward,
               .point = &at,
               .hits = hits});
  }
  // A hit on a living player of another side, counted.
  void count_hit(const Q3Ent& target) { c.accuracy_hits += q3_counts_as_hit(g, target, me()); }
};

Shot take_aim(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  const sh::ViewAxes aim = gc::q3_view_axes(c.ps.view_angles);
  const sh::Vec3f muzzle = gc::q3_muzzle(gc::q3_vec(e.s.pos.base), c.ps.view_height, aim.forward);
  return {g, e, c, aim, muzzle, c.ps.powerups[gc::kQ3PowerQuad] != 0};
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

void fire_rail(Shot& shot, const gc::Q3Arm& arm) {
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
      shot.hurt(target, hit.end, shot.hurts(arm.damage), arm.means);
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

// A missile of `weapon` on `path`, `owner`'s.
Q3Ent& launch(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path) {
  const gc::Q3Missile row = gc::q3_missile(weapon);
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
                                              .means = m.splash_means});
  q3_link(g.space, m);
  return counted;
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
  m.s.pos = gc::q3_bounce(m.s.pos, touched, level.time, m.r.origin, hit.normal, keeps_part);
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
               .point = &at});
  }
  if (m.s.weapon == gc::kQ3GrapplingHook) return land_hook(g, m, hit, other);

  const int32_t facing = q3_dir_byte(hit.normal);
  if (is_flesh(other)) {
    m.s.other_entity = other.s.number;
    q3_add_event(g, m, gc::kQ3EvMissileHit, facing);
  } else {
    const bool metal = hit.surface_flags & gc::kQ3SurfMetalSteps;
    q3_add_event(g, m, metal ? gc::kQ3EvMissileMissMetal : gc::kQ3EvMissileMiss, facing);
  }
  const sh::Vec3f at = gc::q3_snap_towards(hit.end, gc::q3_vec(m.s.pos.base));
  if (burst(g, m, at, hit.entity) && !counted) credit_owner(g, m);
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
  if (weapon != gc::kQ3Gauntlet && weapon != gc::kQ3GrapplingHook) ++shot.c.accuracy_shots;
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
    case gc::Q3Shot::melee:  // the gauntlet hurts while it is held, not when it "fires"
    case gc::Q3Shot::none:
      return;
  }
}

Q3Ent& q3_launch_missile(Q3Game& g, Q3Ent& owner, int32_t weapon, sh::Vec3f start, sh::Vec3f aim) {
  return launch(g, owner, weapon, gc::q3_throw(weapon, start, aim, g.level.time));
}

void q3_weapon_hook_free(Q3Game& g, Q3Ent& hook) {
  Q3Client& owner = g.clients[hook.parent];
  owner.ps.move_flags &= ~gc::kQ3MfGrapplePull;
  owner.hook = -1;
  q3_free(g, hook);
}

void q3_run_missile(Q3Game& g, Q3Ent& m) {
  const auto sweep_to = [&](sh::Vec3f end) {
    return q3_trace(g.space, g.ents, m.r.origin, m.r.mins, m.r.maxs, end, m.r.owner, m.clip_mask);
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
  q3_run_think(g, m);
}

void q3_weapons_think(Q3Game& g, Q3Ent& e) {
  if (e.think == Q3Think::missile_explode) return time_out(g, e);
  // A hook still flying when its time is up is lost; a landed one follows whom it caught, once.
  if (e.s.type != gc::kQ3KindGrapple) return q3_weapon_hook_free(g, e);
  if (e.enemy >= 0) q3_set_origin(e, gc::q3_snap_towards(middle_of(g.ents[e.enemy]), e.r.origin));
  gc::q3_put(g.clients[e.parent].ps.grapple_point, e.r.origin);
}

}  // namespace shooters_edge::server
