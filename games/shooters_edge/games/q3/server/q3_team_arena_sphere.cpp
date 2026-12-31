// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// WHAT MEETS TEAM ARENA'S INVULNERABILITY SPHERE: nothing harms its holder but a mine stuck on
// him, and what is shot at him glances off.
//
// - **Where it meets**: the line a hit came along, run back from where it struck, meets the
//   sphere (42 units round the holder's origin) on the side it came from; a ripple shows there.
// - **A missile** (not a mine) that meets it bounces off as off a wall facing out from the holder,
//   without the half bounce of a grenade, and passes the holder from then on; one whose line
//   misses the sphere passes him by.
// - **A line** (bullets, pellets, the lightning) glances off the same way and goes on from where
//   it met, up to 8192 units (the lightning its own reach), ten times at most; it may then hit
//   the one who fired it. A line that misses the sphere goes on past the holder.
// - Splash and every other harm only ripple it (`q3_sphere_spares`).
//
// ge:summary Team Arena's invulnerability sphere: hits ripple it, shots and missiles glance off
// ge:keywords q3 team-arena invulnerability sphere glance bounce ripple shot-path
// ge:keywords q3_sphere_glance q3_shot_path q3_sphere_spares
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <cstddef>
#include <cstdint>

#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kSphereRadius = 42;
constexpr int32_t kMostGlances = 10;

// Where the line through `point` along `dir`, run back toward where it came from, meets the
// sphere round `middle`; false when it passes by.
bool meet(sh::Vec3f middle, sh::Vec3f dir, sh::Vec3f point, sh::Vec3f& met) {
  sh::Vec3f back = -dir;
  sh::normalize(back);
  const sh::Vec3f off = point - middle;
  const float b = 2 * sh::dot(back, off);
  const float gap = b * b - 4 * (sh::dot(off, off) - kSphereRadius * kSphereRadius);
  if (gap < 0) return false;
  const float run = (gap > 0 ? sh::root_of(gap) - b : -b) / 2;
  met = point + back * run;
  return true;
}

void ripple(Q3Game& g, sh::Vec3f middle, sh::Vec3f met) {
  Q3Ent& mark = q3_temp_entity(g, middle, gc::kQ3EvInvulnerabilityImpact);
  sh::Vec3f facing = gc::q3_to_angles(met - middle);
  facing.x += 90;
  if (facing.x > 360) facing.x -= 360;
  gc::q3_put(mark.s.angles, facing);
}

bool in_sphere(const Q3Game& g, const Q3Ent& target) {
  return target.is_client && g.client_of(target).invulnerable_until > g.level.time;
}

}  // namespace

bool q3_sphere_spares(Q3Game& g, const Q3Ent& target, const Q3Strike& hit) {
  if (hit.means == gc::kQ3MeansJuiced || !in_sphere(g, target)) return false;
  const sh::Vec3f middle = gc::q3_vec(g.client_of(target).ps.origin);
  sh::Vec3f met;
  if (hit.dir && hit.point && meet(middle, *hit.dir, *hit.point, met)) ripple(g, middle, met);
  return true;
}

Q3Glance q3_sphere_glance(Q3Game& g, const Q3Ent& target, sh::Vec3f dir, sh::Vec3f point,
                          sh::Vec3f& met, sh::Vec3f& off) {
  if (!in_sphere(g, target)) return Q3Glance::strikes;
  const sh::Vec3f middle = gc::q3_vec(g.client_of(target).ps.origin);
  if (!meet(middle, dir, point, met)) return Q3Glance::passes;
  ripple(g, middle, met);
  off = met - middle;
  sh::normalize(off);
  return Q3Glance::bounces;
}

sh::Vec3f q3_glance_end(sh::Vec3f from, sh::Vec3f met, sh::Vec3f off, float far) {
  const sh::Vec3f came = met - from;
  sh::Vec3f on = came - off * (2 * sh::dot(came, off));
  sh::normalize(on);
  return sh::mad(met, far, on);
}

Q3ShotPath q3_shot_path(Q3Game& g, const sh::HitRules& hits, sh::Vec3f from, sh::Vec3f end,
                        int32_t pass, float far) {
  Q3ShotPath path;
  for (int32_t n = 0; n < kMostGlances; ++n) {
    path.from = from;
    path.hit = q3_shot_trace(g, hits, from, end, pass);
    if (path.hit.entity >= gc::kQ3EntityWorld) return path;
    const Q3Ent& target = g.ents[path.hit.entity];
    if (!target.take_damage) return path;
    sh::Vec3f along = end - from;
    sh::normalize(along);
    sh::Vec3f met, off;
    const Q3Glance glance = q3_sphere_glance(g, target, along, path.hit.end, met, off);
    if (glance == Q3Glance::strikes) return path;
    path.glanced[static_cast<size_t>(path.glances++)] = {path.hit, from};
    if (glance == Q3Glance::bounces) {
      end = q3_glance_end(from, met, off, far);
      from = met;
      pass = gc::kQ3EntityNone;  // a glance may come back at the one who fired it
    } else {
      from = path.hit.end;
      pass = target.s.number;
    }
  }
  path.struck = false;
  return path;
}

}  // namespace shooters_edge::server
