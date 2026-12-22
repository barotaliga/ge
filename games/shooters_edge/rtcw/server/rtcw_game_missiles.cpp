// Return to Castle Wolfenstein's charges in flight (rtcw_game_missiles.hpp).
//
// ge:summary Return to Castle Wolfenstein's missiles: launch, flight, bounce, fuse, burst, blast
// ge:keywords rtcw missile grenade dynamite rocket launch bounce fuse explode radius-damage
// ge:skill shooter
// ge:test tests/rtcw_missiles_test.cpp
#include "shooters_edge/rtcw/server/rtcw_game_missiles.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

#include "gen3/path.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kStepMs = 100;  // the stride a flight is foreseen by
constexpr int32_t kSky = 0x10;    // a surface nothing strikes
constexpr int32_t kBounces = 0x8000000, kBouncesDull = 0x4000000;  // told to the clients
constexpr float kFloor = 0.2f;  // a surface this level holds what lies on it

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

sh::Vec3f whole(sh::Vec3f v) {
  return {std::nearbyint(v.x), std::nearbyint(v.y), std::nearbyint(v.z)};
}

int32_t byte_of(sh::Vec3f way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

void rest(RtcwEnt& e, sh::Vec3f at) {
  e.s.pos = {};
  put(e.s.pos.base, at);
  e.r.origin = at;
}

void tell_on(RtcwGameRules& r, RtcwEnt& e, int32_t event, int32_t parm) {
  const auto at = size_t(e.s.event_sequence++ & (gc::kRtcwMaxEvents - 1));
  e.s.events[at] = event;
  e.s.event_parms[at] = parm;
  e.r.event_time = r.game.level_time;
}

RtcwTrace sweep(const RtcwGameRules& r, const RtcwEnt& e, sh::Vec3f from, sh::Vec3f to) {
  return g3::space_trace(r.space, r.game.ents.data(), from, e.r.mins, e.r.maxs, to, e.r.owner,
                         gc::rtcw_mask_missile_shot(true));
}

// A bounce, on the path of the missile itself or of one foreseen: `path` left at rest on the
// surface or thrown back from it at `when`. True when it rests.
struct Bounce {
  int32_t struck_ms = 0;  // when it met the surface
  int32_t when = 0;       // when it leaves it
  sh::Vec3f from;         // where from
};
bool thrown_back(g3::Path& path, const gc::RtcwCharge& charge, const RtcwTrace& met,
                 const Bounce& b) {
  path.delta = gc::rtcw_sp_bounce(charge, g3::path_rate_at(path, b.struck_ms), met.normal);
  path.time = b.when;
  const bool rests = gc::rtcw_sp_settles(path.delta, met.normal);
  path.base = rests ? met.end : b.from + met.normal;
  return rests;
}

struct Foreseen {
  bool bursts = false;
  sh::Vec3f at;
  int32_t ms = 0;
};

// Where and when the missile will burst, as far as the world stands still for it.
Foreseen foresee(const RtcwGameRules& r, const RtcwMissileInAir& m) {
  const RtcwEnt& e = r.game.ents[size_t(m.entity)];
  g3::Path path = path_of(e.s.pos);
  const int32_t now = r.game.level_time;
  sh::Vec3f at = g3::path_at(path, now);
  int32_t ms = now + kStepMs;
  for (; ms < m.bursts_ms; ms += kStepMs) {
    const sh::Vec3f to = g3::path_at(path, ms);
    const RtcwTrace way = sweep(r, e, at, to);
    at = way.end;
    if (way.start_solid) return {};
    if (way.fraction == 1) continue;
    if ((way.surface_flags & kSky) != 0) return {};
    if (!m.charge->thrown) break;
    const int32_t struck = ms - kStepMs + int32_t(float(kStepMs) * way.fraction);
    thrown_back(path, *m.charge, way, {struck, ms, g3::path_at(path, struck)});
  }
  return {true, at, m.charge->thrown ? m.bursts_ms : ms};
}

void warn(RtcwGameRules& r, const RtcwMissileInAir& m) {
  const Foreseen f = foresee(r, m);
  if (!f.bursts) return;
  rtcw_campaign_missile(r.game, r.campaign,
                        {.entity = m.entity,
                         .at = r.game.ents[size_t(m.entity)].r.origin,
                         .bursts_at = f.at,
                         .bursts_ms = f.ms,
                         .range = m.load.reach,
                         .name = m.charge->name});
}

// The missile over: `spared` struck by it already. It is left where it is, telling of it.
void burst(RtcwGameRules& r, RtcwMissileInAir& m, sh::Vec3f at, int32_t spared) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  m.burst_at = r.game.level_time;
  m.health = 0;
  e.s.type = 0;
  rest(e, at);
  g3::space_link(r.space, e);
  // The blast may set off others, and so add to nothing here: `m` is not used after it.
  rtcw_blast(r, {.at = at,
                 .shooter = m.shooter,
                 .damage = m.load.blast,
                 .reach = m.load.reach,
                 .cause = m.charge->burst_death,
                 .spared = spared});
}

void burn_out(RtcwGameRules& r, RtcwMissileInAir& m) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  tell_on(r, e, kRtcwSpEventMissileMiss, byte_of({0, 0, 1}));
  burst(r, m, whole(g3::path_at(path_of(e.s.pos), r.game.level_time)), m.entity);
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
                  .blast = true});
    tell_on(r, e, kRtcwSpEventMissileHit, byte_of(met.normal));
    e.s.other_entity = met.entity;
  } else {
    tell_on(r, e, kRtcwSpEventMissileMiss, byte_of(gc::rtcw_scorch_way(flight, met.normal)));
  }
  burst(r, m, met.end, met.entity);
}

void bounce(RtcwGameRules& r, RtcwMissileInAir& m, const RtcwTrace& met) {
  constexpr int32_t kSurfaceKinds = 12;  // the surface's sounds are the flags above these
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  const int32_t since = r.game.level_time - r.game.previous_time;
  const float fraction = met.start_solid ? 0 : met.fraction;
  g3::Path path = path_of(e.s.pos);
  const bool rests = thrown_back(
      path, *m.charge, met,
      {r.game.previous_time + int32_t(float(since) * fraction), r.game.level_time, e.r.origin});
  if (met.normal.z > kFloor) e.s.ground_entity = met.entity;
  if (rests) {
    rest(e, met.end);
    if (m.charge->weapon != gc::kRtcwWeaponDynamite) return;
    // It is nobody's now, and small enough to need aiming at.
    constexpr float kHalf = 4;
    constexpr int32_t kTough = 5;
    e.r.owner = gc::kRtcwEntityWorld;
    e.r.mins = {-kHalf, -kHalf, 0};
    e.r.maxs = {kHalf, kHalf, 2 * kHalf};
    m.health = kTough;
    g3::space_link(r.space, e);
    return;
  }
  put(e.s.pos.base, path.base);
  put(e.s.pos.delta, path.delta);
  e.s.pos.time = path.time;
  e.r.origin = path.base;
  if (!met.start_solid && !rtcw_is_body(r, met.entity))
    tell_on(r, e, kRtcwSpEventBounce, met.surface_flags >> kSurfaceKinds);
}

// One frame of one missile; false when it is gone at once.
bool go_on(RtcwGameRules& r, RtcwMissileInAir& m) {
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  warn(r, m);
  const sh::Vec3f to = g3::path_at(path_of(e.s.pos), r.game.level_time);
  sh::Vec3f flight = to - e.r.origin;
  sh::normalize(flight);
  const RtcwTrace met = sweep(r, e, e.r.origin, to);
  e.r.origin = met.end;
  g3::space_link(r.space, e);
  if (met.fraction < 1 || met.start_solid) {
    if ((met.surface_flags & kSky) != 0) return false;
    if (!m.charge->thrown) {
      strike(r, m, met, flight);
      return true;
    }
    bounce(r, m, met);
  } else if (e.s.pos.delta[0] != 0 || e.s.pos.delta[1] != 0 || e.s.pos.delta[2] != 0) {
    e.s.ground_entity = gc::kRtcwEntityNone;
  }
  if (r.game.level_time >= m.bursts_ms) burn_out(r, m);
  return true;
}

// Whether the blast's middle sees the box from `lo` to `hi`: its middle, or a little to a side.
bool reaches(const RtcwGameRules& r, sh::Vec3f from, const RtcwEnt& e, int32_t entity) {
  constexpr float kAside = 15;
  static constexpr std::array<std::array<float, 2>, 5> kLooks = {
      {{0, 0}, {kAside, kAside}, {kAside, -kAside}, {-kAside, kAside}, {-kAside, -kAside}}};
  const sh::Vec3f middle = (e.r.absmin + e.r.absmax) * 0.5f;
  for (size_t i = 0; i < kLooks.size(); ++i) {
    const sh::Vec3f to = middle + sh::Vec3f{kLooks[i][0], kLooks[i][1], 0};
    const RtcwTrace way = g3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to,
                                          gc::kRtcwEntityNone, gc::kRtcwMaskSolid);
    if (way.fraction == 1 || (i == 0 && way.entity == entity)) return true;
  }
  return false;
}

bool gasses(const RtcwGameRules& r, int32_t slot) {
  const int32_t n = slot < kRtcwWatchSlots ? r.campaign.cast_in[size_t(slot)] : -1;
  return n >= 0 && r.campaign.casts[size_t(n)].setup.character == gc::RtcwCastCharacter::kVenom;
}

}  // namespace

void rtcw_launch(RtcwGameRules& r, int32_t slot, const gc::RtcwCharge& charge) {
  constexpr int32_t kAhead = 50;  // it is this far on its way already when first seen
  constexpr float kHandRight = 20, kTubeRight = 10, kTubeDown = 10, kKick = 64, kStraight = 16;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const RtcwEnt& body = r.game.ents[size_t(slot)];
  const bool cast = (body.r.sv_flags & kRtcwSvCast) != 0;
  const sh::ViewAxes way =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  const sh::Vec3f lean = way.right * ps.lean;
  const sh::Vec3f high{0, 0, float(ps.view_height)};
  const sh::Vec3f side =
      charge.thrown ? way.right * kHandRight : way.right * kTubeRight - way.up * kTubeDown;
  const sh::Vec3f hand = whole(body.r.origin + high + side + lean);

  RtcwMissileInAir m;
  m.charge = &charge;
  m.load = gc::rtcw_sp_load(charge, cast);
  m.shooter = slot;
  m.bursts_ms = r.game.level_time + gc::rtcw_sp_fuse(charge, ps.grenade_time_left);
  gc::RtcwThrow go;
  if (charge.thrown) {
    ps.grenade_time_left = 0;
    go = gc::rtcw_sp_throw(charge, hand, way.forward, ps.view_angles[0]);
    // Never through a wall the arm would have met.
    const float(&at)[3] = body.s.pos.base;
    const RtcwTrace arm =
        g3::space_trace(r.space, r.game.ents.data(), sh::Vec3f{at[0], at[1], at[2]} + high, {}, {},
                        go.from, slot, gc::rtcw_mask_shot(true));
    go.from = arm.end;
    if (gasses(r, slot)) m.load.blast = 0;
    if (charge.weapon == gc::kRtcwWeaponDynamite && !cast)
      r.out.push_back({slot, "dp " + std::to_string((m.bursts_ms - r.game.level_time) / 1000)});
  } else {
    sh::Vec3f aim = way.forward;
    if (!cast) {
      const float shake = gc::rtcw_sp_shake(charge.weapon, ps.aim_spread);
      const float across = float(ge::core::range(r.dice, -1, 1)) * shake;
      const float up = float(ge::core::range(r.dice, -1, 1)) * shake;
      aim = way.forward * kStraight + way.right * across + way.up * up;
      for (int i = 0; i < 3; ++i) ps.velocity[i] -= way.forward[i] * kKick;
    }
    sh::normalize(aim);
    go = {hand, aim * m.load.speed};
  }

  RtcwEnt& e = rtcw_borrow(r);
  m.entity = e.s.number;
  e.s.type = kRtcwTypeMissile;
  e.s.weapon = charge.weapon;
  if (charge.thrown)
    e.s.flags = charge.weapon == gc::kRtcwWeaponDynamite ? kBounces | kBouncesDull : kBounces;
  e.s.pos.kind = charge.thrown ? gc::kRtcwTrGravity : gc::kRtcwTrLinear;
  e.s.pos.time = r.game.level_time - kAhead;
  put(e.s.pos.base, go.from);
  put(e.s.pos.delta, whole(go.velocity));
  e.r.origin = go.from;
  e.r.owner = slot;
  e.r.sv_flags = kRtcwSvUseCurrentOrigin | kRtcwSvBroadcast;
  if (charge.weapon == gc::kRtcwWeaponDynamite) e.r.contents = gc::kRtcwCorpse;
  g3::space_link(r.space, e);
  r.missiles.push_back(m);
}

void rtcw_missiles_frame(RtcwGameRules& r) {
  constexpr int32_t kToldMs = 1000;
  const int32_t now = r.game.level_time;
  // A burst harms and sets off, but launches nothing: the list keeps its length here.
  for (RtcwMissileInAir& m : r.missiles) {
    RtcwEnt& e = r.game.ents[size_t(m.entity)];
    if (e.r.event_time != 0 && now - e.r.event_time > kToldMs) {
      std::fill(std::begin(e.s.events), std::end(e.s.events), 0);
      std::fill(std::begin(e.s.event_parms), std::end(e.s.event_parms), 0);
      e.s.event_sequence = 0;
      e.r.event_time = 0;
    }
    if (m.burst_at >= 0 ? now - m.burst_at <= kToldMs : go_on(r, m)) continue;
    rtcw_give_back(r, m.entity);
    m.entity = -1;
  }
  std::erase_if(r.missiles, [](const RtcwMissileInAir& m) { return m.entity < 0; });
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
    if (!body && e.s.type != kRtcwTypeMissile) continue;
    const sh::Vec3f away = e.r.origin - blast.at;
    const float far = sh::length(away);
    if (far >= std::max(blast.reach, 1.0f) || !reaches(r, blast.at, e, entity)) continue;
    const int32_t damage = gc::rtcw_blast_at(blast.damage, blast.reach, far);
    if (!body) {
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
                  .blast = true});
  }
}

}  // namespace shooters_edge::server
