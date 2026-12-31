// Return to Castle Wolfenstein's charges in flight (rtcw_game_missiles.hpp).
//
// ge:summary Return to Castle Wolfenstein's missiles: launch, flight, bounce, fuse, burst, blast
// ge:keywords rtcw missile grenade dynamite rocket launch bounce fuse explode radius-damage
// ge:skill shooter
// ge:test tests/rtcw_missiles_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

#include "gen3/path.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_barrels.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_strikes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kToldMs = 1000;  // how long a burst is told

g3::Path path_of(const gc::RtcwTrajectory& t) {
  g3::Path p;
  p.kind = t.kind == gc::kRtcwTrGravity  ? g3::PathKind::gravity
           : t.kind == gc::kRtcwTrLinear ? g3::PathKind::linear
                                         : g3::PathKind::still;
  p.time = t.time;
  p.duration = t.duration;
  p.base = {t.base[0], t.base[1], t.base[2]};
  p.delta = {t.delta[0], t.delta[1], t.delta[2]};
  return p;
}

void put(float (&to)[3], sh::Vec3f v) {
  to[0] = v.x;
  to[1] = v.y;
  to[2] = v.z;
}

sh::Vec3f whole(sh::Vec3f v) { return {std::trunc(v.x), std::trunc(v.y), std::trunc(v.z)}; }

int32_t byte_of(sh::Vec3f way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

void rest(RtcwEnt& e, sh::Vec3f at) {
  e.s.pos = {};
  put(e.s.pos.base, at);
  e.r.origin = at;
}

void warn(RtcwGameRules& r, const RtcwMissileInAir& m) {
  if (!r.game.single() || m.charge->name.empty()) return;
  const RtcwFlight flight = rtcw_missile_flight(r.game.ents[size_t(m.entity)]);
  const RtcwMissileEnd end =
      rtcw_missile_foresee(r.game, flight, r.game.level_time, m.bursts_ms, RtcwForesee::kBurst);
  if (!end.bursts) return;
  rtcw_campaign_missile(r.game, r.campaign,
                        {.entity = m.entity,
                         .at = flight.at,
                         .bursts_at = end.at,
                         .bursts_ms = end.ms,
                         .range = m.load.reach,
                         .name = m.charge->name});
}

// Everyone but its shooter within `reach` of `at` who can be seen from there, and by the shooter
// too where `both`, takes `damage`: all of it, or less the further away where `both`.
struct Rays {
  int32_t missile, shooter, cause, damage;
  float reach;
  bool both;
};
void sweep(RtcwGameRules& r, const Rays& ray, sh::Vec3f at) {
  for (int32_t n = 0; n < kRtcwGameClients; ++n) {
    if (n == ray.shooter || !rtcw_is_body(r, n)) continue;
    if (r.game.clients[size_t(n)].stats[gc::kRtcwStatHealth] <= 0) continue;
    const sh::Vec3f way = r.game.ents[size_t(n)].r.origin - at;
    const float away = sh::length(way);
    if (away > ray.reach || !rtcw_open_between(r, at, n)) continue;
    if (ray.both && ray.shooter < kRtcwGameClients &&
        !rtcw_open_between(r, r.game.ents[size_t(ray.shooter)].r.origin, n))
      continue;
    const float share = ray.both ? 1 - std::sqrt(away / ray.reach) : 1;
    const auto damage = int32_t(float(ray.damage) * share);
    if (damage <= 0) continue;
    rtcw_harm(r, {.target = n,
                  .attacker = ray.shooter,
                  .way = way * (1 / std::max(away, 1.0f)),
                  .at = r.game.ents[size_t(n)].r.origin,
                  .damage = damage,
                  .cause = ray.cause,
                  .inflictor = ray.missile,
                  .blast = ray.both,
                  .headless = true});
  }
}

// The missile over: `spared` struck by it already. It is left where it is, telling of it.
void burst(RtcwGameRules& r, RtcwMissileInAir& m, sh::Vec3f at, int32_t spared) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  m.burst_at = r.game.level_time;
  m.health = 0;
  e.s.type = 0;
  rest(e, at);
  g3::space_link(r.space, e);
  constexpr float kShakes = 4;  // times the harm in its middle
  const float shakes = kShakes * float(m.load.blast);
  const bool planted = m.charge->laid && !r.game.single(), smoke = m.charge->burst_death == 0;
  const int32_t planter = m.shooter, side = e.s.team;
  const sh::Vec3f lo = e.r.absmin, hi = e.r.absmax;
  const Rays last{.missile = m.entity,
                  .shooter = m.shooter,
                  .cause = m.charge->burst_death,
                  .damage = m.charge->sweeps,
                  .reach = m.charge->sweeps_reach,
                  .both = true};
  // The blast may set off others, and so add to nothing here: `m` is not used after it.
  rtcw_blast(r, {.at = at,
                 .shooter = m.shooter,
                 .damage = m.load.blast,
                 .reach = m.load.reach,
                 .fades = m.charge->fades,
                 .cause = m.charge->burst_death,
                 .missile = m.entity,
                 .spared = spared});
  if (last.damage > 0) sweep(r, last, at);
  if (!r.game.single() && !smoke) rtcw_match_shake(r, at, shakes);
  if (planted) rtcw_grounds_blown(r, lo, hi, side, planter);
}

void burn_out(RtcwGameRules& r, RtcwMissileInAir& m) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  rtcw_tell_on(r, e, kRtcwSpEventMissileMiss, byte_of({0, 0, 1}));
  burst(r, m, whole(g3::path_at(path_of(e.s.pos), r.game.level_time)), m.entity);
}

// A nail or a bolt met something: it is over, and leaves what a round leaves.
void stick(RtcwGameRules& r, const RtcwMissileInAir& m, const RtcwTrace& met, sh::Vec3f flight) {
  const bool body = rtcw_is_body(r, met.entity);
  rtcw_round_marked(r, m.shooter, flight, met, gc::rtcw_shot_mark(met.end, met.end - flight));
  if (!body) {
    rtcw_break_harm(r, met.entity, m.shooter, m.load.strike, m.charge->strike_death, m.entity);
    return;
  }
  rtcw_harm(r, {.target = met.entity,
                .attacker = m.shooter,
                .way = flight,
                .at = met.end,
                .damage = m.load.strike,
                .cause = m.charge->strike_death,
                .inflictor = m.entity,
                .headless = true});
}

void strike(RtcwGameRules& r, RtcwMissileInAir& m, const RtcwTrace& met, sh::Vec3f flight) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  const bool body = rtcw_is_body(r, met.entity);
  if (body) {
    sh::Vec3f way = g3::path_rate_at(path_of(e.s.pos), r.game.level_time);
    sh::normalize(way);
    rtcw_harm(r, {.target = met.entity,
                  .attacker = m.shooter,
                  .way = way,
                  .at = met.end,
                  .damage = m.load.strike,
                  .cause = m.charge->strike_death,
                  .inflictor = m.entity,
                  .blast = true});
    rtcw_tell_on(r, e, kRtcwSpEventMissileHit, byte_of(met.normal));
    e.s.other_entity = met.entity;
  } else {
    rtcw_break_harm(r, met.entity, m.shooter, m.load.strike, m.charge->strike_death, m.entity);
    rtcw_tell_on(r, e, kRtcwSpEventMissileMiss, byte_of(gc::rtcw_scorch_way(flight, met.normal)));
  }
  burst(r, m, met.end, met.entity);
}

void bounce(RtcwGameRules& r, RtcwMissileInAir& m, RtcwFlight& flight, const RtcwTrace& met) {
  constexpr int32_t kSurfaceKinds = 12;  // the surface's sounds are the flags above these
  constexpr float kFloor = 0.2f;         // a surface this level holds what lies on it
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  const int32_t was = r.game.previous_time, now = r.game.level_time;
  // One that lies under water bounces no less: nothing tells it it is there.
  const RtcwBounceAt at{.hit_ms = was + int32_t(float(now - was) * met.fraction), .now = now};
  const bool goes = rtcw_missile_bounce(flight, met, at);
  if (met.normal.z > kFloor) e.s.ground_entity = met.entity;
  e.s.pos = flight.path;
  e.r.origin = flight.at;
  if (goes) {
    if (!met.start_solid && !m.trail && !rtcw_is_body(r, met.entity))
      rtcw_tell_on(r, e, m.lid ? kRtcwSpEventLidBounce : kRtcwSpEventBounce,
                   m.lid ? 0 : met.surface_flags >> kSurfaceKinds);
    return;
  }
  if (!m.charge->laid) return;
  e.r.owner = gc::kRtcwEntityWorld;  // nobody's now: whoever laid it can reach it too
  if (!r.game.single()) return;
  // Small enough to need aiming at.
  constexpr float kHalf = 4;
  constexpr int32_t kTough = 5;
  e.r.mins = {-kHalf, -kHalf, 0};
  e.r.maxs = {kHalf, kHalf, 2 * kHalf};
  m.health = kTough;
  g3::space_link(r.space, e);
}

// Unarmed dynamite in its last moments sinks into the ground: false once it is gone.
bool lies_on(RtcwGameRules& r, RtcwMissileInAir& m) {
  constexpr int32_t kSinksMs = 1500;
  constexpr float kPerMs = 0.01f;
  const int32_t left = m.bursts_ms - r.game.level_time;
  if (left > kSinksMs) return true;
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  e.r.contents = 0;
  e.s.pos.kind = gc::kRtcwTrStationary;
  e.s.pos.base[2] -= kPerMs * float(r.game.level_time - r.game.previous_time);
  return left > 0;
}

// One frame of one missile; false when it is gone at once.
bool go_on(RtcwGameRules& r, RtcwMissileInAir& m) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  if (m.unarmed && !lies_on(r, m)) return false;
  if (m.unarmed && e.r.contents == 0) {  // it sinks, and strikes nothing on the way
    e.r.origin = {e.s.pos.base[0], e.s.pos.base[1], e.s.pos.base[2]};
    g3::space_link(r.space, e);
    return true;
  }
  if (!m.lid) warn(r, m);
  RtcwFlight flight = rtcw_missile_flight(e);
  sh::Vec3f way = g3::path_at(path_of(e.s.pos), r.game.level_time) - flight.at;
  sh::normalize(way);
  const RtcwTrace met = rtcw_missile_advance(r.game, flight, r.game.level_time);
  e.r.origin = flight.at;
  g3::space_link(r.space, e);
  if (met.fraction < 1 || met.start_solid) {
    if ((met.surface_flags & kRtcwSurfaceSwallows) != 0) return false;
    // It goes through what it can break outright: a thrown one still bounces off the pieces.
    constexpr int32_t kThrownBreaks = 6, kRocketBreaks = 999;
    rtcw_break_struck(r, met.entity, m.shooter, m.charge->thrown ? kThrownBreaks : kRocketBreaks,
                      m.charge->thrown ? gc::kRtcwDeathGrenade : m.charge->strike_death);
    const bool hurts = rtcw_is_body(r, met.entity) || rtcw_break_frail(r, met.entity);
    if (m.charge->inert) {
      stick(r, m, met, way);
      return false;
    }
    if (m.lid || m.charge->touchy ? hurts : !m.charge->thrown) {
      strike(r, m, met, way);
      return true;
    }
    bounce(r, m, flight, met);
  } else if (e.s.pos.delta[0] != 0 || e.s.pos.delta[1] != 0 || e.s.pos.delta[2] != 0) {
    e.s.ground_entity = gc::kRtcwEntityNone;
  }
  constexpr int32_t kRaysMs = 100;
  if (m.charge->rays > 0 && m.burst_at < 0 &&
      r.game.level_time / kRaysMs != r.game.previous_time / kRaysMs)
    sweep(r,
          {.missile = m.entity,
           .shooter = m.shooter,
           .cause = m.charge->strike_death,
           .damage = m.charge->rays,
           .reach = m.charge->rays_reach,
           .both = false},
          e.r.origin);
  if (r.game.level_time < m.bursts_ms) return true;
  if (m.lid || m.trail || m.charge->inert) return false;
  if (m.calls) {
    rtcw_match_call_bombs(r, m);
    return true;
  }
  burn_out(r, m);
  return true;
}

// How far `at` lies outside the entity's box.
float outside(sh::Vec3f at, const RtcwEnt& e) {
  sh::Vec3f off{};
  for (int i = 0; i < 3; ++i)
    off[i] = std::max({e.r.absmin[i] - at[i], at[i] - e.r.absmax[i], 0.0f});
  return sh::length(off);
}

bool gasses(const RtcwGameRules& r, int32_t slot) {
  const int32_t n = slot < kRtcwWatchSlots ? r.campaign.cast_in[size_t(slot)] : -1;
  return n >= 0 && r.campaign.casts[size_t(n)].setup.character == gc::RtcwCastCharacter::kVenom;
}

void fly_straight(const RtcwGameRules& r, RtcwFlight& go, sh::Vec3f from, sh::Vec3f speed) {
  constexpr int32_t kAhead = 50;  // it is this far on its way already when first seen
  go.at = from;
  go.path.kind = gc::kRtcwTrLinear;
  go.path.time = r.game.level_time - kAhead;
  put(go.path.base, from);
  put(go.path.delta, whole(speed));
}

// `charge` from a thing of the level, which has no hand to weaken it.
RtcwMissileInAir sent_by(const RtcwGameRules& r, int32_t entity, const gc::RtcwCharge& charge) {
  RtcwMissileInAir m;
  m.charge = &charge;
  m.load = gc::rtcw_sp_load(charge, false);
  m.shooter = entity;
  m.bursts_ms = r.game.level_time + gc::rtcw_sp_fuse(charge, 0);
  return m;
}

}  // namespace

RtcwEnt& rtcw_missile_send(RtcwGameRules& r, RtcwMissileInAir& m, const RtcwFlight& go) {
  RtcwEnt& e = rtcw_borrow(r);
  m.entity = e.s.number;
  e.s.type = kRtcwTypeMissile;
  e.s.weapon = m.charge->weapon;
  e.s.flags = go.flags;
  e.s.pos = go.path;
  e.r.origin = go.at;
  e.r.owner = m.shooter;
  e.r.sv_flags = kRtcwSvUseCurrentOrigin | kRtcwSvBroadcast;
  if (m.charge->laid) e.r.contents = gc::kRtcwCorpse;
  g3::space_link(r.space, e);
  r.missiles.push_back(m);
  if (r.game.single() && m.shooter == 0 && go.path.kind == gc::kRtcwTrLinear)
    rtcw_campaign_guest_offered(r.game, r.campaign, m.shooter, go.at,
                                {go.path.delta[0], go.path.delta[1], go.path.delta[2]});
  return e;
}

void rtcw_launch(RtcwGameRules& r, int32_t slot, const gc::RtcwCharge& charge) {
  constexpr float kTubeRight = 10, kTubeDown = 10, kKick = 64, kStraight = 16;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const RtcwEnt& body = r.game.ents[size_t(slot)];
  const bool cast = (body.r.sv_flags & kRtcwSvCast) != 0;
  const sh::ViewAxes way =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  RtcwMissileInAir m;
  m.charge = &charge;
  m.load = gc::rtcw_sp_load(charge, cast);
  m.shooter = slot;
  m.bursts_ms = r.game.level_time + gc::rtcw_sp_fuse(charge, ps.grenade_time_left);
  RtcwFlight go;
  if (charge.thrown) {
    ps.grenade_time_left = 0;
    go = rtcw_grenade_throw(r.game,
                            {.origin = body.r.origin + way.right * ps.lean,
                             .view = {ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]},
                             .view_height = float(ps.view_height),
                             .slot = slot},
                            charge.weapon, r.game.level_time);
    if (gasses(r, slot)) m.load.blast = 0;
    if (charge.laid && !cast)
      r.out.push_back({slot, "dp " + std::to_string((m.bursts_ms - r.game.level_time) / 1000)});
  } else {
    sh::Vec3f aim = way.forward;
    if (!cast) {
      const float shake = gc::rtcw_sp_shake(charge.weapon, r.aim_was[size_t(slot)]);
      const float across = float(ge::core::range(r.dice, -1, 1)) * shake;
      const float up = float(ge::core::range(r.dice, -1, 1)) * shake;
      aim = way.forward * kStraight + way.right * across + way.up * up;
      for (int i = 0; i < 3; ++i) ps.velocity[i] -= way.forward[i] * kKick;
    }
    sh::normalize(aim);
    const sh::Vec3f high{0, 0, float(ps.view_height)};
    const sh::Vec3f tube = way.right * (kTubeRight + ps.lean) - way.up * kTubeDown;
    fly_straight(r, go, whole(body.r.origin + high + tube), aim * m.load.speed);
  }

  rtcw_missile_send(r, m, go);
}

void rtcw_launch_from(RtcwGameRules& r, int32_t entity, sh::Vec3f at, sh::Vec3f way,
                      const gc::RtcwCharge& charge) {
  RtcwMissileInAir m = sent_by(r, entity, charge);
  RtcwFlight go;
  fly_straight(r, go, at, way * m.load.speed);
  rtcw_missile_send(r, m, go);
}

void rtcw_lob_from(RtcwGameRules& r, int32_t entity, sh::Vec3f at, sh::Vec3f speed,
                   const gc::RtcwCharge& charge) {
  RtcwMissileInAir m = sent_by(r, entity, charge);
  RtcwFlight go;
  fly_straight(r, go, at, speed);
  go.path.kind = gc::kRtcwTrGravity;
  rtcw_missile_send(r, m, go);
}

void rtcw_missile_crushed(RtcwGameRules& r, int32_t entity) {
  for (RtcwMissileInAir& m : r.missiles) {
    if (m.entity != entity || m.burst_at >= 0) continue;
    m.burst_at = r.game.level_time - kToldMs - 1;  // spent, with nothing to tell
    g3::space_unlink(r.space, r.game.ents[size_t(entity)]);
  }
}

void rtcw_missiles_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  // A burst may launch another, as a live grenade falls out of a dying hand: that one waits for the
  // next frame. Each is an entity of its own, so with room for all of them none moves meanwhile.
  r.missiles.reserve(r.game.ents.size());
  const size_t flying = r.missiles.size();
  for (size_t i = 0; i < flying; ++i) {
    RtcwMissileInAir& m = r.missiles[i];
    RtcwEnt& e = r.game.ents[size_t(m.entity)];
    rtcw_hush(r, e);
    if (m.burst_at >= 0 ? now - m.burst_at <= kToldMs : go_on(r, m)) continue;
    rtcw_give_back(r, m.entity);
    m.entity = -1;
  }
  std::erase_if(r.missiles, [](const RtcwMissileInAir& m) { return m.entity < 0; });
}

RtcwMissileInAir* rtcw_missile_at(RtcwGameRules& r, int32_t entity) {
  for (RtcwMissileInAir& m : r.missiles)
    if (m.entity == entity && m.burst_at < 0) return &m;
  return nullptr;
}

bool rtcw_missile_shot(RtcwGameRules& r, int32_t entity, int32_t damage) {
  constexpr int32_t kSparkMs = 10;
  const auto m = std::find_if(r.missiles.begin(), r.missiles.end(),
                              [&](const auto& it) { return it.entity == entity && it.health > 0; });
  if (m == r.missiles.end()) return false;
  m->health = std::max(m->health - damage, 0);
  if (m->health == 0) m->bursts_ms = r.game.level_time + kSparkMs;
  return true;
}

bool rtcw_open_between(const RtcwGameRules& r, sh::Vec3f from, int32_t entity) {
  constexpr float kAside = 15;
  static constexpr std::array<std::array<float, 2>, 5> kLooks = {
      {{0, 0}, {kAside, kAside}, {kAside, -kAside}, {-kAside, kAside}, {-kAside, -kAside}}};
  const RtcwEnt& e = r.game.ents[size_t(entity)];
  const sh::Vec3f middle = (e.r.absmin + e.r.absmax) * 0.5f;
  for (size_t i = 0; i < kLooks.size(); ++i) {
    const sh::Vec3f to = middle + sh::Vec3f{kLooks[i][0], kLooks[i][1], 0};
    const RtcwTrace way = g3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to,
                                          gc::kRtcwEntityNone, gc::kRtcwMaskSolid);
    if (way.fraction == 1 || (i == 0 && way.entity == entity)) return true;
  }
  return false;
}

void rtcw_blast(RtcwGameRules& r, const RtcwBlast& blast) {
  constexpr float kCorner = 1.41421356f;  // the box searched holds the whole ball
  constexpr float kLift = 24;             // bodies are driven up more than away
  constexpr int kMost = 256;
  const sh::Vec3f half = sh::Vec3f{1, 1, 1} * (kCorner * std::max(blast.reach, 1.0f));
  std::array<int32_t, kMost> near{};
  const int n = g3::space_entities_in_box(r.space, r.game.ents.data(), blast.at - half,
                                          blast.at + half, near.data(), kMost);
  for (int i = 0; i < n; ++i) {
    const int32_t entity = near[size_t(i)];
    if (entity == blast.spared) continue;
    const RtcwEnt& e = r.game.ents[size_t(entity)];
    const bool body = rtcw_is_body(r, entity);
    const bool brush = e.r.brush_model;
    if (!body && e.s.type != kRtcwTypeMissile && !rtcw_break_frail(r, entity)) continue;
    const sh::Vec3f away = e.r.origin - blast.at;
    const float far = brush ? outside(blast.at, e) : sh::length(away);
    if (far >= std::max(blast.reach, 1.0f) || !rtcw_open_between(r, blast.at, entity)) continue;
    const int32_t damage = gc::rtcw_blast_at(blast.damage, blast.reach, far, blast.fades);
    if (!body) {
      if (!rtcw_break_harm(r, entity, blast.shooter, damage, blast.cause, gc::kRtcwEntityWorld))
        rtcw_missile_shot(r, entity, damage);
      continue;
    }
    sh::Vec3f way = away + sh::Vec3f{0, 0, kLift};
    sh::normalize(way);
    rtcw_harm(r, {.target = entity,
                  .attacker = blast.shooter,
                  .way = way,
                  .at = blast.at,
                  .damage = damage,
                  .cause = blast.cause,
                  .inflictor = blast.missile,
                  .blast = true});
  }
}

}  // namespace shooters_edge::server
