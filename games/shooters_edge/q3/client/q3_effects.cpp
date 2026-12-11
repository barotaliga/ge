// Quake III Arena's events turned into effects with a life: q3_effects.hpp.
//
// ge:summary Quake III Arena's effects: each weapon's burst as a row, the live list aged
// ge:keywords q3 effects burst mark rail-trail blood plum explosion-light
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_effects_test.cpp
#include "shooters_edge/q3/client/q3_effects.hpp"

#include <algorithm>
#include <bit>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr int32_t kBurstMs = 600, kBloodMs = 500, kFlashMs = 500;
constexpr int32_t kGibsMs = 5000, kPlumMs = 4000;
constexpr int32_t kNoMark = 255;  // a rail's direction byte on a surface that takes none

// A weapon's burst: the mark and its radius, whether fire balls out, the light and the life.
struct Burst {
  int32_t weapon;
  float radius;
  float reach = 0;
  int32_t life_ms = kBurstMs;
  std::array<float, 3> colour = {1.0f, 1.0f, 0.0f};
  Q3Mark mark = Q3Mark::none;
  bool ball = false;
};
constexpr Burst kBursts[] = {
    {.weapon = gc::kQ3Machinegun, .radius = 8, .mark = Q3Mark::bullet},
    {.weapon = gc::kQ3Shotgun, .radius = 4, .mark = Q3Mark::bullet},
    {.weapon = gc::kQ3GrenadeLauncher,
     .radius = 64,
     .reach = 300,
     .mark = Q3Mark::burn,
     .ball = true},
    {.weapon = gc::kQ3RocketLauncher,
     .radius = 64,
     .reach = 300,
     .life_ms = 1000,
     .colour = {1.0f, 0.75f, 0.0f},
     .mark = Q3Mark::burn,
     .ball = true},
    {.weapon = gc::kQ3LightningGun, .radius = 12, .mark = Q3Mark::hole},
    {.weapon = gc::kQ3Railgun, .radius = 24, .mark = Q3Mark::energy},
    {.weapon = gc::kQ3PlasmaGun, .radius = 16, .mark = Q3Mark::energy},
    {.weapon = gc::kQ3Bfg, .radius = 32, .mark = Q3Mark::burn, .ball = true},
    {.weapon = gc::kQ3Nailgun, .radius = 12, .mark = Q3Mark::hole},
    {.weapon = gc::kQ3ProxLauncher, .radius = 64, .reach = 300, .mark = Q3Mark::burn, .ball = true},
};

// The weapons whose shot bursts on a body as on a wall, beside the blood.
constexpr int32_t kBurstsOnBodies[] = {gc::kQ3GrenadeLauncher, gc::kQ3RocketLauncher,
                                       gc::kQ3ProxLauncher, gc::kQ3Nailgun};

Q3LiveEffect born(Q3EffectKind kind, const Q3EffectAsk& ask, int32_t now, int32_t life) {
  Q3LiveEffect e;
  e.shown.kind = kind;
  e.shown.at = ask.at;
  e.shown.born_ms = now;
  e.born_ms = now, e.life_ms = life;
  return e;
}

// A colour number as light: one bit a channel.
std::array<float, 3> rgb(int32_t number) {
  std::array<float, 3> out{};
  for (size_t c = 0; c < 3; c++) out[c] = float((number >> c) & 1);
  return out;
}

// Blood from `whose` body, where the ask is.
Q3LiveEffect blood(const Q3EffectAsk& ask, int32_t whose, int32_t now) {
  Q3LiveEffect e = born(Q3EffectKind::blood, ask, now, kBloodMs);
  e.shown.owner = whose >= 0 && whose < gc::kQ3MaxClients ? whose : -1;
  return e;
}

// `weapon`'s burst at the ask's place, facing by the direction byte; nothing for a weapon
// that leaves none.
void burst(int32_t weapon, const Q3EffectAsk& ask, int32_t now, std::vector<Q3LiveEffect>& live) {
  const auto row = std::ranges::find(kBursts, weapon, &Burst::weapon);
  if (row == std::end(kBursts)) return;
  Q3LiveEffect e = born(Q3EffectKind::burst, ask, now, row->life_ms);
  if (ask.parm >= 0 && ask.parm < gc::protocol::kDirections) {
    const gc::protocol::Direction& off = gc::protocol::directions()[size_t(ask.parm)];
    e.shown.facing = {off[0], off[1], off[2]};
  }
  e.shown.weapon = weapon;
  e.shown.mark = row->mark, e.shown.mark_radius = row->radius, e.shown.ball = row->ball;
  e.light_reach = row->reach, e.light_colour = row->colour;
  live.push_back(e);
}

// A share 0..1 that is the same for the same place, time and salt.
float share_of(const ge::shooter::Vec3f& at, int32_t now, uint32_t salt) {
  uint32_t h = uint32_t(now) * 2246822519u + salt * 3266489917u;
  for (const float v : {at.x, at.y, at.z}) {
    h ^= std::bit_cast<uint32_t>(v);
    h *= 2654435761u;
    h ^= h >> 15;
  }
  return float(h >> 8) / float(1u << 24);
}

// By the ask's chance, a bullet's tracer somewhere along its way from the muzzle.
void tracer(const Q3EffectAsk& ask, int32_t now, std::vector<Q3LiveEffect>& live) {
  if (!ask.has_muzzle || !(ask.tracer_chance > 0)) return;
  ge::shooter::Vec3f way = ask.at - ask.muzzle;
  const float far = ge::shooter::normalize(way);
  if (far < 100 || !(share_of(ask.at, now, 1) < ask.tracer_chance)) return;
  const float from = 50 + share_of(ask.at, now, 2) * (far - 60);
  const float to = std::min(far, from + ask.tracer_length);
  Q3LiveEffect e = born(Q3EffectKind::tracer, ask, now, 0);
  e.shown.at = ge::shooter::mad(ask.muzzle, from, way);
  e.shown.to = ge::shooter::mad(ask.muzzle, to, way);
  e.shown.width = ask.tracer_width;
  live.push_back(e);
}

// A bullet's mark keeps the muzzle it left, for its way under water, as its tracer does: only
// while tracers may be drawn.
void from_muzzle(const Q3EffectAsk& ask, Q3LiveEffect& e) {
  if (!ask.has_muzzle || !(ask.tracer_chance > 0)) return;
  e.shown.from_muzzle = true;
  e.shown.to = ask.muzzle;
}

}  // namespace

void q3_effects_start(const Q3EffectAsk& ask, int32_t now_ms, std::vector<Q3LiveEffect>& live) {
  switch (ask.event) {
    case gc::kQ3EvBulletHitWall:
      tracer(ask, now_ms, live);
      burst(gc::kQ3Machinegun, ask, now_ms, live);
      from_muzzle(ask, live.back());
      break;
    case gc::kQ3EvMissileMiss:
    case gc::kQ3EvMissileMissMetal:
      burst(ask.weapon, ask, now_ms, live);
      break;
    case gc::kQ3EvJumpPad:
      live.push_back(born(Q3EffectKind::pad_puff, ask, now_ms, 0));
      break;
    case gc::kQ3EvBulletHitFlesh:
      tracer(ask, now_ms, live);
      live.push_back(blood(ask, ask.parm, now_ms));
      from_muzzle(ask, live.back());
      break;
    case gc::kQ3EvMissileHit:
      live.push_back(blood(ask, ask.other, now_ms));
      if (std::ranges::find(kBurstsOnBodies, ask.weapon) != std::end(kBurstsOnBodies))
        burst(ask.weapon, ask, now_ms, live);
      break;
    case gc::kQ3EvRailTrail: {
      Q3LiveEffect line = born(Q3EffectKind::rail, ask, now_ms, std::max(ask.rail_ms, 1));
      line.shown.at = ask.far, line.shown.to = ask.at;
      line.shown.owner = ask.client, line.shown.weapon = gc::kQ3Railgun;
      line.shown.colour = rgb(ask.colour), line.shown.colour2 = rgb(ask.colour2);
      live.push_back(line);
      if (ask.parm != kNoMark) {
        burst(gc::kQ3Railgun, ask, now_ms, live);
        live.back().shown.owner = ask.client;
        live.back().shown.colour = line.shown.colour,
        live.back().shown.colour2 = line.shown.colour2;
      }
      break;
    }
    case gc::kQ3EvShotgun: {
      Q3LiveEffect shot = born(Q3EffectKind::spread, ask, now_ms, 1);
      shot.shown.to = ask.far, shot.shown.number = ask.parm;
      shot.shown.owner = ask.other, shot.shown.weapon = gc::kQ3Shotgun;
      live.push_back(shot);
      break;
    }
    case gc::kQ3EvPlayerTeleportIn:
    case gc::kQ3EvPlayerTeleportOut:
      live.push_back(born(Q3EffectKind::flash, ask, now_ms, kFlashMs));
      break;
    case gc::kQ3EvGibPlayer:
      live.push_back(born(Q3EffectKind::gibs, ask, now_ms, kGibsMs));
      break;
    case gc::kQ3EvScorePlum:
      if (ask.other >= 0 && ask.other == ask.viewer) {
        Q3LiveEffect plum = born(Q3EffectKind::plum, ask, now_ms, kPlumMs);
        plum.shown.number = ask.count, plum.shown.owner = ask.other;
        live.push_back(plum);
      }
      break;
    default:
      break;
  }
}

void q3_effects_show(std::vector<Q3LiveEffect>& live, int32_t now_ms, Q3Scene& scene) {
  std::erase_if(live, [now_ms](const Q3LiveEffect& e) {
    return now_ms < e.born_ms || (now_ms >= e.born_ms + e.life_ms && e.listed);
  });
  for (Q3LiveEffect& e : live) {
    // An effect is listed once at least, however long the frame that bore it took.
    const float age = std::min(1.0f, float(now_ms - e.born_ms) / float(std::max(1, e.life_ms)));
    e.shown.age = age;
    e.shown.fresh = !e.listed;
    e.shown.light_reach = e.light_reach;
    e.listed = true;
    scene.effects.push_back(e.shown);
    const float reach = q3_effect_light_reach(e.shown);
    if (reach > 0)
      scene.lights.push_back({.entity = -1,
                              .origin = e.shown.at,
                              .colour = e.light_colour,
                              .reach = reach,
                              .effect = int32_t(scene.effects.size() - 1)});
  }
}

}  // namespace shooters_edge::client
