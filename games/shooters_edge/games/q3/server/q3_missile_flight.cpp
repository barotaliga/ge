// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S MISSILES FLOWN TO THEIR END (q3_weapons.cpp fires them).
//
// - **A frame** sweeps a missile from where it was to where its trajectory puts it (its owner let
//   through): a surface that takes no mark swallows it, something that takes no damage bounces
//   one that bounces, a player in Team Arena's sphere turns it away, and anything else ends it:
//   the one it hit takes its damage, everyone else in reach its blast. Left alone, it goes off
//   when its time is up. An ended missile stays as its explosion's event and is removed once
//   clients were told.
// - **The grapple's hook** stays where it lands (on a player: at his middle) and tells its
//   owner's move where to pull.
// - **Another game's BFG ball** (worn weapons) lashes the players near it every tenth of a second
//   while it flies and bursts on everyone it and its owner both see.
//
// ge:summary Quake III Arena's missiles flown: swept, swallowed, bounced, turned away, burst
// ge:keywords q3 q3-weapons missile run-missile impact bounce explode splash grapple hook
// ge:keywords bfg-ball lasers missile-time-out
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <cstdint>

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server {

namespace {

bool takes_mark(const gc::Q3Trace& hit) { return !(hit.surface_flags & gc::kQ3SurfNoImpact); }
bool is_flesh(const Q3Ent& e) { return e.take_damage && e.is_client; }
sh::Vec3f middle_of(const Q3Ent& e) { return e.r.origin + (e.r.mins + e.r.maxs) * 0.5f; }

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
#if SE_REMIX_Q2_Q3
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
#endif  // SE_REMIX_Q2_Q3: only Quake II's BFG ball strikes with lasers

// Its time is up in the air: it goes off where it is, facing up.
void time_out(Q3Game& g, Q3Ent& m) {
  q3_add_event(g, m, gc::kQ3EvMissileMiss, q3_dir_byte({0, 0, 1}));
  if (burst(g, m, gc::q3_whole(gc::q3_at(m.s.pos, g.level.time)), m.s.number)) credit_owner(g, m);
}

// A missile bounced off what it met (`off_sphere`: off a sphere, whole, quietly).
void rebound(Q3Game& g, Q3Ent& m, const gc::Q3Trace& hit, bool off_sphere = false) {
  const Q3Level& level = g.level;
  const bool keeps_part = (m.s.flags & gc::kQ3EfBounceHalf) && !off_sphere;
  const int32_t touched = gc::q3_hit_ms(level.previous_time, level.time, hit.fraction);
  m.s.pos = m.other_bounce != nullptr && !off_sphere
                ? gc::q3_other_bounce(m.s.pos, touched, level.time, m.r.origin, hit.normal,
                                      *m.other_bounce)
                : gc::q3_bounce(m.s.pos, touched, level.time, m.r.origin, hit.normal, keeps_part);
  m.r.origin = gc::q3_vec(m.s.pos.base);
  if (!off_sphere) q3_add_event(g, m, gc::kQ3EvGrenadeBounce, 0);
}

// A missile (not a mine) at a player in the sphere glances off it, or passes him by; either way
// it passes him from then on. False: it strikes him.
bool glance_off(Q3Game& g, Q3Ent& m, gc::Q3Trace hit, const Q3Ent& other) {
  if (m.s.weapon == gc::kQ3ProxLauncher || !other.take_damage) return false;
  sh::Vec3f way = gc::q3_vec(m.s.pos.delta), met, off;
  sh::normalize(way);
  const Q3Glance glance = q3_sphere_glance(g, other, way, gc::q3_vec(m.s.pos.base), met, off);
  if (glance == Q3Glance::strikes) return false;
  if (glance == Q3Glance::bounces) {
    hit.normal = off;
    rebound(g, m, hit, true);
  }
  m.target_ent = other.s.number;
  return true;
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
  q3_hook_bit(g, hook);
  for (Q3Ent* stays : {&hook, &puff}) q3_link(g.space, *stays);
}

// A missile met something on its way.
void strike(Q3Game& g, Q3Ent& m, gc::Q3Trace hit) {
  Q3Ent& other = g.ents[hit.entity];
  const int32_t bouncy = m.s.flags & (gc::kQ3EfBounce | gc::kQ3EfBounceHalf);
  if (bouncy && !other.take_damage) return rebound(g, m, hit);
  if (glance_off(g, m, hit, other)) return;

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
  if (m.s.weapon == gc::kQ3GrapplingHook) {
    if (q3_hook_met(g, m, other.take_damage)) return;
    return land_hook(g, m, hit, other);
  }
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

}  // namespace

void q3_missile_time_out(Q3Game& g, Q3Ent& m) { time_out(g, m); }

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
      if (q3_hook_met(g, m, true)) return;  // the sky takes a thrown hook
      // Swallowed: a hook's owner may throw another.
      if (Q3Client* owner = q3_player(g, m.parent); owner && owner->hook == m.s.number)
        owner->hook = -1;
      return q3_free(g, m);
    }
    strike(g, m, hit);
    if (m.s.type != gc::kQ3KindMissile) return;
  }
  q3_mine_left_owner(g, m);
#if SE_REMIX_Q2_Q3
  if (m.lasers_at != 0 && g.level.time >= m.lasers_at) ball_lasers(g, m);
#endif
  q3_run_think(g, m);
}

}  // namespace shooters_edge::server
