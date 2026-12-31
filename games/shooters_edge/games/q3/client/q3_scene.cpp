// Quake III Arena's frame sorted for a drawer (q3_scene.hpp).
//
// ge:summary Quake III Arena's snapshot entities sorted into the scene's figures, items, shots
// ge:keywords q3 scene q3_scene_add q3_scene_own figure item missile light constant-light
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_scene_test.cpp
#include "shooters_edge/games/q3/client/q3_scene.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"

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
  f.marks = e.flags;
  f.jump_mark = (e.flags & gc::kQ3EfTeleportBit) != 0;
  return f;
}

}  // namespace

void q3_scene_add(Q3Scene& scene, const gc::Q3EntityState& e) {
  if (e.type >= gc::kQ3KindEvents || (e.flags & gc::kQ3EfNoDraw) != 0) return;
  const Vec3f at = gc::q3_at(e.pos, scene.time_ms);
  const Vec3f turned = gc::q3_at(e.apos, scene.time_ms);
  switch (e.type) {
    case gc::kQ3KindPlayer: {
      Q3SceneFigure f = figure_of(e, at, turned, scene.time_ms);
      if (e.pos.kind == gc::kQ3TrLinearStop) {
        f.path = e.pos;
        if (!scene.runs_on) f.origin = {e.pos.base[0], e.pos.base[1], e.pos.base[2]};
      }
      scene.figures.push_back(f);
      break;
    }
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
                             .resting = e.pos.kind == gc::kQ3TrStationary,
                             .team = e.generic1,
                             .model = e.weapon == gc::kQ3GrapplingHook ? e.model : 0});
      break;
    case gc::kQ3KindGeneral:
    case gc::kQ3KindMover: {
      // Its own model is a prop unless it is the map's brushes; the second one always is.
      const bool brushes = e.type == gc::kQ3KindMover && e.solid == kQ3SolidBrush;
      for (const int32_t model : {brushes ? 0 : e.model, e.model2})
        if (model > 0 && model < kQ3NamedModels)
          scene.props.push_back({.entity = e.number,
                                 .model = model,
                                 .origin = at,
                                 .angles = turned,
                                 .moves = e.type == gc::kQ3KindMover});
      break;
    }
    case gc::kQ3KindTeam:
      scene.bases.push_back({.entity = e.number,
                             .team = e.model,
                             .state = e.frame,
                             .health = e.model2,
                             .origin = at,
                             .angles = {e.angles[0], e.angles[1], e.angles[2]}});
      return;
    case gc::kQ3KindBeam:
      scene.beams.push_back({.entity = e.number,
                             .from = {e.pos.base[0], e.pos.base[1], e.pos.base[2]},
                             .to = {e.origin2[0], e.origin2[1], e.origin2[2]}});
      return;
    default:  // a portal, a speaker, a trigger: nothing lit either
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
  f.bob_cycle = own.bob_cycle;
  scene.figures.push_back(f);
}

float q3_line_meets_box(const Vec3f& from, const Vec3f& to, const Vec3f& origin,
                        const float mins[3], const float maxs[3]) {
  // The slab of each axis narrows the stretch of the line that lies inside the box.
  const float a[3] = {from.x - origin.x, from.y - origin.y, from.z - origin.z};
  const float d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
  float enter = 0, leave = 1;
  for (int k = 0; k < 3; ++k) {
    if (d[k] == 0) {
      if (a[k] < mins[k] || a[k] > maxs[k]) return 1;
      continue;
    }
    float first = (mins[k] - a[k]) / d[k], second = (maxs[k] - a[k]) / d[k];
    if (first > second) std::swap(first, second);
    enter = std::max(enter, first);
    leave = std::min(leave, second);
    if (enter > leave) return 1;
  }
  return enter;
}

namespace {

// How far the weapon held firing in the lightning gun's slot reaches (0: another game's, whose
// shots draw no line), and whether it is a stream of fire (a lent flamethrower's).
float held_reach(const Q3Scene& scene, bool& fire) {
  fire = false;
  if (const ge::classic::LentArm* lent = server::q3_lent_arm(scene.wear, gc::kQ3LightningGun)) {
    fire = lent->shot == ge::classic::LentShot::flame;
    return fire || lent->shot == ge::classic::LentShot::arc ? lent->reach : 0;
  }
  // Another game's in the slot: its own beam's reach, or none (Quake II's chaingun).
  if (scene.wear != nullptr && !scene.wear->by_row)
    if (const profiles::WeaponRow* row = scene.wear->arm[size_t(gc::kQ3LightningGun)];
        row != nullptr)
      return row->fire == profiles::Fire::beam || row->fire == profiles::Fire::q3_lightning
                 ? row->reach
                 : 0;
  return gc::kQ3LightningReach;
}

}  // namespace

void q3_scene_lines(Q3Scene& scene) {
  bool fire = false;
  const float reach = held_reach(scene, fire);
  constexpr int32_t kStandingEye = 26;  // units above a figure's place
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.kind != Q3EffectKind::spread || !e.fresh) continue;
    for (const Vec3f& end : gc::q3_pellet_ends(e.at, e.to, e.number))
      scene.lines.push_back({.weapon = gc::kQ3Shotgun, .owner = e.owner, .from = e.at, .to = end});
  }
  for (const Q3SceneFigure& f : scene.figures) {
    if (!f.firing || f.pose.dead || f.weapon != gc::kQ3LightningGun || reach <= 0) continue;
    const Vec3f aim =
        ge::shooter::angle_vectors({f.pose.view[0], f.pose.view[1], f.pose.view[2]}).forward;
    const Vec3f from = gc::q3_muzzle(f.origin, kStandingEye, aim);
    scene.lines.push_back({.weapon = gc::kQ3LightningGun,
                           .owner = f.client,
                           .from = from,
                           .to = ge::shooter::mad(from, reach, aim),
                           .fire = fire});
  }
  // A grapple's hook out past arm's reach: a bolt back to its holder, from a little under the
  // eye.
  constexpr float kHookNear = 64, kHookUnderEye = 6;
  constexpr float kGunAhead = 16, kGunAside = 6;  // Quake II's cable: at the weapon he holds
  for (const Q3SceneShot& s : scene.shots) {
    if (!s.hook && s.model <= 0) continue;  // Quake II's is on its cable as it flies too
    for (const Q3SceneFigure& f : scene.figures) {
      if (f.entity != s.owner) continue;
      const ge::shooter::ViewAxes aim =
          ge::shooter::angle_vectors({f.pose.view[0], f.pose.view[1], f.pose.view[2]});
      Vec3f from =
          ge::shooter::mad(f.origin + Vec3f{0, 0, float(kStandingEye)}, -kHookUnderEye, aim.up);
      if (s.model > 0) from = from + aim.forward * kGunAhead + aim.right * kGunAside;
      if (ge::shooter::length(s.origin - from) >= kHookNear)
        scene.lines.push_back({.weapon = gc::kQ3GrapplingHook,
                               .owner = f.client,
                               .from = from,
                               .to = s.origin,
                               .cable = s.model > 0});
      break;
    }
  }
}

void q3_scene_run_on(Q3Scene& scene, int32_t late_ms) {
  if (!scene.runs_on || late_ms <= 0) return;
  bool moved = false;
  for (Q3SceneFigure& f : scene.figures) {
    if (f.own || f.path.kind != gc::kQ3TrLinearStop) continue;
    f.origin = gc::q3_at(f.path, scene.time_ms + late_ms);
    moved = true;
  }
  if (!moved) return;
  scene.lines.clear();
  q3_scene_lines(scene);
}

void q3_scene_true_bolt(Q3Scene& scene, const Vec3f& view, float truth) {
  if (truth == 0) return;
  constexpr int32_t kStandingEye = 26;
  bool fire = false;
  const float reach = held_reach(scene, fire);
  for (const Q3SceneFigure& f : scene.figures) {
    if (!f.own || !f.firing || f.pose.dead || f.weapon != gc::kQ3LightningGun) continue;
    float turned[3] = {};
    for (int k = 0; k < 3; k++) {
      float behind =
          f.pose.view[size_t(k)] - view[k];  // the server's look from the view's, -180..180
      behind -= 360.0f * float(behind > 180) - 360.0f * float(behind < -180);
      turned[size_t(k)] = view[k] + behind * (1 - truth);
    }
    const Vec3f aim = ge::shooter::angle_vectors({turned[0], turned[1], turned[2]}).forward;
    const Vec3f from = gc::q3_muzzle(f.origin, kStandingEye, aim);
    for (Q3SceneLine& l : scene.lines)
      if (l.weapon == gc::kQ3LightningGun && l.owner == f.client) {
        l.from = from;
        l.to = ge::shooter::mad(from, reach, aim);
      }
  }
}

namespace {

// Whether two places are near enough to be drawn between.
bool near_enough(const Vec3f& from, const Vec3f& to) {
  const Vec3f gap = to - from;
  return ge::shooter::dot(gap, gap) <= kQ3GlideMost * kQ3GlideMost;
}

// `to` moved back towards `from`; false (and `to` kept) when they are too far apart.
bool between(const Vec3f& from, float f, Vec3f& to) {
  const Vec3f gap = to - from;
  if (ge::shooter::dot(gap, gap) > kQ3GlideMost * kQ3GlideMost) return false;
  to = ge::shooter::mad(from, f, gap);
  return true;
}

// An angle of the newer drawn `f` of the way from `from`, the shortest way round.
float turned_between(float from, float to, float f) {
  float gap = to - from;
  while (gap > 180) gap -= 360;
  while (gap < -180) gap += 360;
  return from + gap * f;
}

// The one of `list` with `entity`'s number, or null.
template <typename Row>
const Row* same(const std::vector<Row>& list, int32_t entity) {
  const auto at = std::ranges::find(list, entity, &Row::entity);
  return at == list.end() ? nullptr : &*at;
}

}  // namespace

float q3_effect_light_reach(const Q3SceneEffect& e, float pace) {
  // A kamikaze's light is its ball of fire's: as wide as the ball is.
  if (e.kind == Q3EffectKind::kamikaze)
    return q3_kamikaze_look(int32_t(e.age * float(kQ3KamikazeMs))).light;
  const float age = e.age * pace;
  const float lit = age < 0.5f ? 1.0f : age < 1 ? 2.0f * (1.0f - age) : 0.0f;
  return e.light_reach * lit;
}

void q3_scene_glide(const Q3Scene& from, float f, Q3Scene& scene, const Q3Scene* before,
                    const Q3Scene* next, const LerpSpans& spans) {
  if (!(f < 1)) return;
  f = std::max(0.0f, f);
  const int32_t newest = scene.time_ms;
  scene.time_ms = from.time_ms + int32_t(float(newest - from.time_ms) * f);
  const int32_t ahead = newest - scene.time_ms;
  for (Q3SceneFigure& fig : scene.figures) {
    fig.pose.now_ms = scene.time_ms;
    const Q3SceneFigure* was = same(from.figures, fig.entity);
    // The flash starts as the drawn clock reaches the snapshot its shot is new to, and runs on
    // the drawn clock from there.
    if (was != nullptr && was->fired_ms == 0 && was->shot_stamp == fig.shot_stamp)
      fig.flash_ms = scene.time_ms - from.time_ms;
    else if (fig.fired_ms == 0)
      fig.flash_ms = -1;
    if (was == nullptr || was->own != fig.own || was->jump_mark != fig.jump_mark) continue;
    // The figure in the scenes either side, when it glides out of and into them: the curve.
    const auto beside = [&](const Q3Scene* other, const Q3SceneFigure& near) {
      const Q3SceneFigure* it = other != nullptr ? same(other->figures, fig.entity) : nullptr;
      return it != nullptr && it->own == near.own && it->jump_mark == near.jump_mark &&
                     near_enough(it->origin, near.origin)
                 ? it
                 : nullptr;
    };
    const Q3SceneFigure* older = beside(before, *was);
    const Q3SceneFigure* newer = beside(next, fig);
    if (older == nullptr && newer == nullptr) {
      if (!between(was->origin, f, fig.origin)) continue;
      for (size_t k = 0; k < fig.pose.view.size(); k++)
        fig.pose.view[k] = turned_between(was->pose.view[k], fig.pose.view[k], f);
      continue;
    }
    if (!near_enough(was->origin, fig.origin)) continue;
    const auto curved = [&](float a, float move, const float* came, const float* goes) {
      const float leave = came != nullptr ? lerp_knot(*came, move, spans.before) : move;
      const float arrive =
          goes != nullptr ? lerp_knot(move, *goes, spans.after) / spans.after : move;
      return a + lerp_curve(f, leave, move, arrive);
    };
    const auto place = [&](float Vec3f::*m) {
      const float came = older != nullptr ? was->origin.*m - older->origin.*m : 0;
      const float goes = newer != nullptr ? newer->origin.*m - fig.origin.*m : 0;
      return curved(was->origin.*m, fig.origin.*m - was->origin.*m,
                    older != nullptr ? &came : nullptr, newer != nullptr ? &goes : nullptr);
    };
    fig.origin = {place(&Vec3f::x), place(&Vec3f::y), place(&Vec3f::z)};
    const auto turn = [](float a, float b) { return turned_between(a, b, 1) - a; };
    for (size_t k = 0; k < fig.pose.view.size(); k++) {
      const float a = was->pose.view[k], b = fig.pose.view[k];
      const float came = older != nullptr ? turn(older->pose.view[k], a) : 0;
      const float goes = newer != nullptr ? turn(b, newer->pose.view[k]) : 0;
      fig.pose.view[k] = curved(a, turn(a, b), older != nullptr ? &came : nullptr,
                                newer != nullptr ? &goes : nullptr);
    }
  }
  for (Q3SceneItem& item : scene.items) {
    if (item.back_ms >= 0) item.back_ms = std::max(0, item.back_ms - ahead);
    if (const Q3SceneItem* was = same(from.items, item.entity); was != nullptr)
      between(was->origin, f, item.origin);
  }
  for (Q3SceneReturning& r : scene.returning) r.left_ms += ahead;
  for (Q3SceneProp& prop : scene.props) {  // a mover's two props ride together
    const auto was = std::ranges::find_if(from.props, [&](const Q3SceneProp& w) {
      return w.entity == prop.entity && w.model == prop.model;
    });
    if (was == from.props.end() || !between(was->origin, f, prop.origin)) continue;
    prop.angles = {turned_between(was->angles.x, prop.angles.x, f),
                   turned_between(was->angles.y, prop.angles.y, f),
                   turned_between(was->angles.z, prop.angles.z, f)};
  }
  for (Q3SceneShot& shot : scene.shots)
    if (const Q3SceneShot* was = same(from.shots, shot.entity);
        was != nullptr && was->weapon == shot.weapon)
      between(was->origin, f, shot.origin);
  for (Q3SceneLight& light : scene.lights) {
    if (light.entity < 0) continue;  // an effect's own: it is where the effect is
    if (const Q3SceneLight* was = same(from.lights, light.entity); was != nullptr)
      between(was->origin, f, light.origin);
  }
  // An effect's age runs evenly from its birth, so the drawn moment's is the newest's scaled
  // by how much of its life so far the drawn moment has seen; one not yet begun is at its start.
  for (Q3SceneEffect& fx : scene.effects) {
    const int32_t lived = newest - fx.born_ms;
    if (lived <= 0 || !(fx.age > 0)) continue;
    fx.age *= float(std::max(0, lived - ahead)) / float(lived);
  }
  // A burst's light is as bright as its effect at the drawn moment.
  for (Q3SceneLight& light : scene.lights)
    if (light.effect >= 0 && size_t(light.effect) < scene.effects.size())
      light.reach = q3_effect_light_reach(scene.effects[size_t(light.effect)]);
  // The lines again, from where the figures are drawn.
  scene.lines.clear();
  q3_scene_lines(scene);
}

}  // namespace shooters_edge::client
