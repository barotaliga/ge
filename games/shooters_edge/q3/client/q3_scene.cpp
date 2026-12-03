// Quake III Arena's frame sorted for a drawer (q3_scene.hpp).
//
// ge:summary Quake III Arena's snapshot entities sorted into the scene's figures, items, shots
// ge:keywords q3 scene q3_scene_add q3_scene_own figure item missile light constant-light
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_scene_test.cpp
#include "shooters_edge/q3/client/q3_scene.hpp"

#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

// The light an entity carries is four bytes: red, green, blue, and its reach in fours of a unit.
void carried_light(Q3Scene& scene, const gc::Q3EntityState& e, Vec3f at) {
  const auto byte = [&](int shift) { return float(uint32_t(e.constant_light) >> shift & 0xffu); };
  if (e.constant_light == 0) return;
  scene.lights.push_back({.entity = e.number,
                          .origin = at,
                          .colour = {byte(0) / 255, byte(8) / 255, byte(16) / 255},
                          .reach = byte(24) * 4});
}

Q3SceneFigure figure_of(const gc::Q3EntityState& e, Vec3f at, Vec3f turned, int32_t now) {
  Q3SceneFigure f;
  f.entity = e.number;
  f.client = e.client;
  f.origin = at;
  f.pose.view = {turned.x, turned.y, turned.z};
  f.pose.velocity = {e.pos.delta[0], e.pos.delta[1], e.pos.delta[2]};
  f.pose.legs_anim = e.legs_anim;
  f.pose.torso_anim = e.torso_anim;
  f.pose.move_dir = int32_t(e.angles2[1]);
  f.pose.dead = (e.flags & gc::kQ3EfDead) != 0;
  f.pose.haste = (e.powerups & 1 << gc::kQ3PowerHaste) != 0;
  f.pose.now_ms = now;
  f.weapon = e.weapon;
  f.powers = e.powerups;
  f.firing = (e.flags & gc::kQ3EfFiring) != 0;
  f.jump_mark = (e.flags & gc::kQ3EfTeleportBit) != 0;
  return f;
}

}  // namespace

void q3_scene_add(Q3Scene& scene, const gc::Q3EntityState& e) {
  if (e.type >= gc::kQ3KindEvents || (e.flags & gc::kQ3EfNoDraw) != 0) return;
  const Vec3f at = gc::q3_at(e.pos, scene.time_ms);
  const Vec3f turned = gc::q3_at(e.apos, scene.time_ms);
  switch (e.type) {
    case gc::kQ3KindPlayer:
      scene.figures.push_back(figure_of(e, at, turned, scene.time_ms));
      break;
    case gc::kQ3KindItem:
      scene.items.push_back({.entity = e.number, .item = e.model, .origin = at, .angles = turned});
      break;
    case gc::kQ3KindMissile:
    case gc::kQ3KindGrapple:
      scene.shots.push_back({.entity = e.number,
                             .weapon = e.weapon,
                             .hook = e.type == gc::kQ3KindGrapple,
                             .owner = e.other_entity,
                             .origin = at,
                             .angles = turned,
                             .velocity = gc::q3_rate_at(e.pos, scene.time_ms),
                             .launch = {e.pos.delta[0], e.pos.delta[1], e.pos.delta[2]},
                             .resting = e.pos.kind == gc::kQ3TrStationary});
      break;
    case gc::kQ3KindGeneral:
    case gc::kQ3KindMover:
      break;
    default:  // a beam, a portal, a speaker, a trigger: nothing lit either
      return;
  }
  carried_light(scene, e, at);
}

void q3_scene_own(Q3Scene& scene, const gc::Q3PlayerState& own) {
  gc::Q3PlayerState copy = own;  // the turn into an entity moves its event counter on
  gc::Q3EntityState e = {};
  gc::q3_player_to_entity(copy, e, false);
  if (e.type != gc::kQ3KindPlayer || (e.flags & gc::kQ3EfNoDraw) != 0) return;
  const Vec3f at = {own.origin[0], own.origin[1], own.origin[2]};
  const Vec3f turned = {own.view_angles[0], own.view_angles[1], own.view_angles[2]};
  Q3SceneFigure f = figure_of(e, at, turned, scene.time_ms);
  f.own = true;
  scene.figures.push_back(f);
}

void q3_scene_lines(Q3Scene& scene) {
  constexpr int32_t kStandingEye = 26;  // units above a figure's place
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.kind != Q3EffectKind::spread || !e.fresh) continue;
    for (const Vec3f& end : gc::q3_pellet_ends(e.at, e.to, e.number))
      scene.lines.push_back({.weapon = gc::kQ3Shotgun, .owner = e.owner, .from = e.at, .to = end});
  }
  for (const Q3SceneFigure& f : scene.figures) {
    if (!f.firing || f.pose.dead || f.weapon != gc::kQ3LightningGun) continue;
    const Vec3f aim =
        ge::shooter::angle_vectors({f.pose.view[0], f.pose.view[1], f.pose.view[2]}).forward;
    const Vec3f from = gc::q3_muzzle(f.origin, kStandingEye, aim);
    scene.lines.push_back({.weapon = gc::kQ3LightningGun,
                           .owner = f.client,
                           .from = from,
                           .to = ge::shooter::mad(from, gc::kQ3LightningReach, aim)});
  }
}

}  // namespace shooters_edge::client
