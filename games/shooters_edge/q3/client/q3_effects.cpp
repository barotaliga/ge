// Quake III Arena's events turned into effects with a life: q3_effects.hpp.
//
// ge:summary Quake III Arena's effects: each weapon's burst as a row, the live list aged
// ge:keywords q3 effects burst mark rail-trail blood plum explosion-light
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_effects_test.cpp
#include "shooters_edge/q3/client/q3_effects.hpp"

#include <algorithm>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_dirs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr int32_t kBurstMs = 600, kRailMs = 400, kBloodMs = 500, kFlashMs = 500;
constexpr int32_t kGibsMs = 5000, kPlumMs = 4000;
constexpr int32_t kNoMark = 255;  // a rail's direction byte on a surface that takes none

// A weapon's burst: the mark and its radius, whether fire balls out, the light and the life.
struct Burst {
  int32_t weapon;
  Q3Mark mark;
  float radius;
  bool ball = false;
  float reach = 0;
  std::array<float, 3> colour = {1.0f, 1.0f, 0.0f};
  int32_t life_ms = kBurstMs;
};
constexpr Burst kBursts[] = {
    {gc::kQ3Machinegun, Q3Mark::bullet, 8},
    {gc::kQ3Shotgun, Q3Mark::bullet, 4},
    {gc::kQ3GrenadeLauncher, Q3Mark::burn, 64, true, 300},
    {gc::kQ3RocketLauncher, Q3Mark::burn, 64, true, 300, {1.0f, 0.75f, 0.0f}, 1000},
    {gc::kQ3LightningGun, Q3Mark::hole, 12},
    {gc::kQ3Railgun, Q3Mark::energy, 24},
    {gc::kQ3PlasmaGun, Q3Mark::energy, 16},
    {gc::kQ3Bfg, Q3Mark::burn, 32, true},
};

Q3LiveEffect born(Q3EffectKind kind, const Q3EffectAsk& ask, int32_t now, int32_t life) {
  Q3LiveEffect e;
  e.shown.kind = kind;
  e.shown.at = ask.at;
  e.born_ms = now, e.life_ms = life;
  return e;
}

// `weapon`'s burst at the ask's place, facing by the direction byte; nothing for a weapon
// that leaves none.
void burst(int32_t weapon, const Q3EffectAsk& ask, int32_t now, std::vector<Q3LiveEffect>& live) {
  const auto row = std::ranges::find(kBursts, weapon, &Burst::weapon);
  if (row == std::end(kBursts)) return;
  Q3LiveEffect e = born(Q3EffectKind::burst, ask, now, row->life_ms);
  const std::array<float, 3> off = gc::q3_dir_of(ask.parm);
  e.shown.facing = {off[0], off[1], off[2]};
  e.shown.weapon = weapon;
  e.shown.mark = row->mark, e.shown.mark_radius = row->radius, e.shown.ball = row->ball;
  e.light_reach = row->reach, e.light_colour = row->colour;
  live.push_back(e);
}

}  // namespace

void q3_effects_start(const Q3EffectAsk& ask, int32_t now_ms, std::vector<Q3LiveEffect>& live) {
  switch (ask.event) {
    case gc::kQ3EvBulletHitWall:
      burst(gc::kQ3Machinegun, ask, now_ms, live);
      break;
    case gc::kQ3EvMissileMiss:
    case gc::kQ3EvMissileMissMetal:
      burst(ask.weapon, ask, now_ms, live);
      break;
    case gc::kQ3EvBulletHitFlesh:
      live.push_back(born(Q3EffectKind::blood, ask, now_ms, kBloodMs));
      break;
    case gc::kQ3EvMissileHit:
      live.push_back(born(Q3EffectKind::blood, ask, now_ms, kBloodMs));
      if (ask.weapon == gc::kQ3GrenadeLauncher || ask.weapon == gc::kQ3RocketLauncher)
        burst(ask.weapon, ask, now_ms, live);
      break;
    case gc::kQ3EvRailTrail: {
      Q3LiveEffect line = born(Q3EffectKind::rail, ask, now_ms, kRailMs);
      line.shown.at = ask.far, line.shown.to = ask.at;
      line.shown.owner = ask.client, line.shown.weapon = gc::kQ3Railgun;
      live.push_back(line);
      if (ask.parm != kNoMark) burst(gc::kQ3Railgun, ask, now_ms, live);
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
    e.listed = true;
    scene.effects.push_back(e.shown);
    const float lit = age < 0.5f ? 1.0f : 2.0f * (1.0f - age);
    if (e.light_reach > 0 && lit > 0)
      scene.lights.push_back({.entity = -1,
                              .origin = e.shown.at,
                              .colour = e.light_colour,
                              .reach = e.light_reach * lit});
  }
}

}  // namespace shooters_edge::client
