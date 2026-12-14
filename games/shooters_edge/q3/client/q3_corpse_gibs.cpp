// Quake III Arena's burst bodies thrown by the blow's energy (q3_corpse_gibs.hpp).
//
// ge:summary Quake III Arena's burst bodies thrown by the blow's energy (v_ragdoll_gibs)
// ge:keywords v_ragdoll_gibs corpse-burst q3_corpse_gibs energy pieces
// ge:skill shooter
// ge:test tests/shooters_edge_corpse_burst_test.cpp
#include "shooters_edge/q3/client/q3_corpse_gibs.hpp"

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooters_edge/app/corpse_burst.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace fx = effects;
namespace gc = ge::classic;
using Vec3f = ge::shooter::Vec3f;

constexpr double kUnitM = ge::brush::kUnitM;
constexpr float kNearUnits = 64;     // a hit this near the burst is on that body
constexpr float kBlastUnits = 240;   // a blast this near may have burst it
constexpr double kRailDamage = 100;  // a rail through it; also the burst none was seen for
constexpr float kLyingUnits = 16;    // the body's points under where the game says it burst
constexpr int kBodyPoints = 9;       // from the feet to the head
constexpr double kBodyLongM = 1.7;   // feet to head
constexpr float kFleshKept = 0.2f;   // the share of its speed a piece keeps off a surface
constexpr double kDegrees = 57.29577951308232;

// A weapon's raw damage to a body it strikes square.
double weapon_damage(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3Gauntlet:
      return 50;
    case gc::kQ3Machinegun:
    case gc::kQ3Chaingun:
      return 7;
    case gc::kQ3Shotgun:
      return 10;
    case gc::kQ3LightningGun:
      return 8;
    case gc::kQ3PlasmaGun:
    case gc::kQ3Nailgun:
      return 20;
    default:  // the launchers, the rail, the BFG
      return kRailDamage;
  }
}

// Map units (z up) to the world's metres (y up), and back.
void to_world(const Vec3f& v, double out[3]) {
  out[0] = v.x * kUnitM, out[1] = v.z * kUnitM, out[2] = v.y * kUnitM;
}
Vec3f to_map(const double w[3]) {
  return {float(w[0] / kUnitM), float(w[2] / kUnitM), float(w[1] / kUnitM)};
}

float apart(const Vec3f& a, const Vec3f& b) { return ge::shooter::length(a - b); }

// The way from `a` to `b` in the world's axes, unit (up when they meet).
void way_of(const Vec3f& a, const Vec3f& b, double out[3]) {
  double wa[3], wb[3];
  to_world(a, wa);
  to_world(b, wb);
  const double d[3] = {wb[0] - wa[0], wb[1] - wa[1], wb[2] - wa[2]};
  const double l = ge::core::hypot(ge::core::hypot(d[0], d[1]), d[2]);
  for (int k = 0; k < 3; ++k) out[k] = l > 1e-9 ? d[k] / l : (k == 1 ? 1 : 0);
}

// The point of the line from `a` to `b` nearest `p`.
Vec3f nearest_on(const Vec3f& a, const Vec3f& b, const Vec3f& p) {
  const Vec3f d = b - a;
  const float len2 = ge::shooter::dot(d, d);
  const float f = len2 > 0 ? std::clamp(ge::shooter::dot(p - a, d) / len2, 0.0f, 1.0f) : 0.0f;
  return ge::shooter::mad(a, f, d);
}

// The hardest blow the scene's fresh effects show on the body at `at`.
void hardest_blow(const Q3Scene& scene, const Vec3f& at, fx::CorpseBurst& b) {
  b.damage = 0;
  for (const Q3SceneEffect& e : scene.effects) {
    if (!e.fresh) continue;
    double damage = 0, dir[3] = {0, 1, 0};
    bool blast = false;
    if (e.kind == Q3EffectKind::burst && e.ball && apart(e.at, at) < kBlastUnits) {
      damage = fx::blast_damage_at(double(apart(e.at, at)) * kUnitM);
      blast = true;
    } else if (e.kind == Q3EffectKind::burst && apart(e.at, at) < kNearUnits) {
      damage = weapon_damage(e.weapon);
      way_of(e.at, at, dir);
    } else if (e.kind == Q3EffectKind::rail && apart(nearest_on(e.at, e.to, at), at) < kNearUnits) {
      damage = kRailDamage;
      way_of(e.at, e.to, dir);
    } else if (e.kind == Q3EffectKind::blood && apart(e.at, at) < kNearUnits) {
      damage = weapon_damage(e.weapon);
      if (e.from_muzzle) way_of(e.to, e.at, dir);
    }
    if (damage <= b.damage) continue;
    b.damage = damage;
    b.blast = blast;
    to_world(e.at, b.centre);
    for (int k = 0; k < 3; ++k) b.dir[k] = dir[k];
  }
  if (b.damage <= 0) {  // nothing seen: a rail's worth, straight up
    b.damage = kRailDamage;
    b.blast = false;
    b.dir[0] = b.dir[2] = 0;
    b.dir[1] = 1;
  }
}

}  // namespace

LimpBlow q3_burst_blow(const Q3Scene& scene, const Vec3f& at, double t) {
  LimpBlow out;
  out.t = t;
  out.damage = 0;
  to_world(at, out.at);
  out.dir[1] = 1;  // nothing seen: a rail's worth, straight up through its middle
  for (const Q3SceneEffect& e : scene.effects) {
    if (!e.fresh) continue;
    double damage = 0, dir[3] = {0, 1, 0};
    Vec3f hit = e.at;
    bool blast = false, beam = false;
    if (e.kind == Q3EffectKind::burst && e.ball && apart(e.at, at) < kBlastUnits) {
      damage = fx::blast_damage_at(double(apart(e.at, at)) * kUnitM);
      blast = true;
    } else if (e.kind == Q3EffectKind::burst && apart(e.at, at) < kNearUnits) {
      damage = weapon_damage(e.weapon);
      way_of(e.at, at, dir);
    } else if (e.kind == Q3EffectKind::rail && apart(nearest_on(e.at, e.to, at), at) < kNearUnits) {
      damage = kRailDamage;
      way_of(e.at, e.to, dir);
      hit = nearest_on(e.at, e.to, at);
      beam = true;  // the slug slices the body along its line (r_gore)
    } else if (e.kind == Q3EffectKind::blood && apart(e.at, at) < kNearUnits) {
      damage = weapon_damage(e.weapon);
      if (e.from_muzzle) way_of(e.to, e.at, dir);
    }
    if (damage <= out.damage) continue;
    out.damage = damage;
    out.blast = blast;
    out.beam = beam;
    to_world(hit, out.at);
    for (int k = 0; k < 3; ++k) out.dir[k] = blast ? 0 : dir[k];
  }
  if (out.damage <= 0) out.damage = kRailDamage;
  return out;
}

std::vector<Q3Gib> q3_corpse_gibs(const Q3Scene& scene, const Q3SceneEffect& burst, int32_t now_ms,
                                  uint32_t seed) {
  // The body lying where it burst, along a way the seed picks, its head at the far end, a little
  // up off the floor.
  std::vector<double> at, vel;
  const double yaw = double(seed % 3600u) * (ge::core::kTau / 3600.0);
  const Vec3f lying{burst.at.x, burst.at.y, burst.at.z - kLyingUnits};
  double mid[3];
  to_world(lying, mid);
  for (int i = 0; i < kBodyPoints; ++i) {
    const double along = (double(i) / (kBodyPoints - 1) - 0.5) * kBodyLongM;
    const double up = i == kBodyPoints - 1 ? 0.12 : 0.05;
    at.insert(at.end(), {mid[0] + along * ge::core::libm::cos(yaw), mid[1] + up,
                         mid[2] + along * ge::core::libm::sin(yaw)});
    vel.insert(vel.end(), {0.0, 0.0, 0.0});
  }
  fx::CorpseBurst b;
  b.at = at;
  b.vel = vel;
  hardest_blow(scene, burst.at, b);
  std::vector<fx::BurstPiece> pieces;
  fx::corpse_burst(b, seed, pieces);
  // The game's own pieces as the models and lives they keep: its skull or brain for the head,
  // its abdomen, arm, chest and the rest for the others in turn.
  const std::array<Q3Gib, kQ3GibPieces> own = q3_gibs_thrown(burst.at, now_ms, seed);
  std::vector<Q3Gib> out;
  size_t next_body = 1;
  for (const fx::BurstPiece& p : pieces) {
    size_t from = 0;
    if (!p.head) {
      from = next_body;
      next_body = next_body + 1 < own.size() ? next_body + 1 : 1;
    }
    Q3Gib gib = own[from];
    gib.from = gib.seen = to_map(p.at);
    gib.speed = to_map(p.vel);
    gib.kept = kFleshKept;
    gib.scale = p.scale;
    gib.spun = true;
    gib.lay = {float(p.spin[0] * 7), float(p.spin[1] * 11), float(p.spin[2] * 13)};
    gib.turning = {float(p.spin[0] * kDegrees), float(p.spin[1] * kDegrees),
                   float(p.spin[2] * kDegrees)};
    out.push_back(gib);
  }
  return out;
}

}  // namespace shooters_edge::client
