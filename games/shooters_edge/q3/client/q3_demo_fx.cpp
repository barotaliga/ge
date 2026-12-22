// Quake III's rockets, grenades and blasts added to a demo's effects (q3_demo_fx.hpp).
//
// ge:summary q3_demo_fx: the scene's rockets, grenades and new blasts into the shared effects
// ge:keywords q3 effects_frame q3_scene_fx shared-effects rocket grenade blast
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_demo_fx_test.cpp
#include "shooters_edge/q3/client/q3_demo_fx.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>

#include "shooter/vec.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

// A shooter's gun's point: this high over the origin, this far ahead along the view (map units).
constexpr float kGunHigh = 24, kGunAhead = 16;
// The shotgun's two hulls, out at once as the shot leaves.
constexpr Ejection kQ3Pair{Casing::hull, 2, 0, 0.03f, 8, 2, 1, 1.4f, 1.6f, 0.3f};

bool q3_shared_hit(int32_t weapon) {
  return weapon == gc::kQ3Machinegun || weapon == gc::kQ3Shotgun || weapon == gc::kQ3Chaingun ||
         weapon == gc::kQ3Nailgun;
}

std::string_view q3_round_name(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3Machinegun:
    case gc::kQ3Chaingun:
      return "round.bullet";
    case gc::kQ3Shotgun:
      return "round.pellet";
    case gc::kQ3Nailgun:
      return "round.spike";
    case gc::kQ3Railgun:
      return "round.slug";
    case gc::kQ3PlasmaGun:
      return "round.plasma";
    default:
      return {};
  }
}

std::string_view q3_glow_name(int32_t weapon) {
  if (weapon == gc::kQ3Railgun) return "q3_slug_mark";
  if (weapon == gc::kQ3PlasmaGun) return "q3_bolt_mark";
  if (weapon == gc::kQ3Bfg) return "q3_ball_mark";
  return {};
}

bool q3_shared_shot(int32_t weapon) {
  return weapon == gc::kQ3RocketLauncher || weapon == gc::kQ3GrenadeLauncher ||
         weapon == gc::kQ3ProxLauncher;
}

bool q3_shared_trail(int32_t weapon) {
  return weapon == gc::kQ3PlasmaGun || weapon == gc::kQ3Bfg || weapon == gc::kQ3Nailgun;
}

std::span<const std::string_view> q3_hand_fires() {
  // The base game's guns, then Team Arena's (nailgun, proximity launcher, chain gun).
  static constexpr std::string_view kFires[gc::kQ3TeamArenaWeaponCount] = {
      "", "", "v_machn", "v_shotg", "v_launch", "v_rocket", "",
      "", "", "",        "",        "v_nail",   "v_launch", "v_chain"};
  return kFires;
}

bool q3_shared_muzzle(int32_t weapon) {
  return weapon >= 0 && weapon < gc::kQ3TeamArenaWeaponCount &&
         !q3_hand_fires()[size_t(weapon)].empty();
}

namespace {

// The bubbles a shot or a missile leaves under water over `from` to `to`, one every `space` units:
// sent as the line it went (the shared loop keeps the stretch of it under water).
void bubbles_along(const Vec3f& from, const Vec3f& to, int32_t space, DemoFx& fx) {
  Effect wet;
  wet.kind = EffectKind::named_trail;
  wet.name = kQ3BubblesTrail;
  wet.line = true;
  wet.end = from;
  wet.at = to;
  wet.count = space;
  fx.effects.push_back(wet);
}

// A missile whose trail turns to bubbles under water (a smoke trail's: the rocket's, the
// grenades', the nails').
bool bubbles_behind(int32_t weapon) {
  return weapon == gc::kQ3RocketLauncher || weapon == gc::kQ3GrenadeLauncher ||
         weapon == gc::kQ3ProxLauncher || weapon == gc::kQ3Nailgun;
}

}  // namespace

void q3_pellet_rounds(const Q3Scene& scene, const Q3SceneEffect& spread, DemoFx& fx) {
  for (const Vec3f& end : gc::q3_pellet_ends(spread.at, spread.to, spread.number)) {
    // The first living body it meets but its shooter's, else the open: the walls are the shared
    // effects' to find (Effect::line).
    float reach = 1;
    for (const Q3SceneFigure& body : scene.figures) {
      if (body.client == spread.owner || body.pose.dead) continue;
      reach =
          std::min(reach, q3_line_meets_box(spread.at, end, body.origin, kQ3BodyMins, kQ3BodyMaxs));
    }
    Effect round;
    round.kind = reach < 1 ? EffectKind::blood : EffectKind::impact;
    round.line = true;
    round.round = q3_round_name(gc::kQ3Shotgun);
    round.end = spread.at;
    round.at = ge::shooter::mad(spread.at, reach, end - spread.at);
    fx.effects.push_back(round);
    bubbles_along(round.end, round.at, kQ3ShotBubbleSpace, fx);
  }
}

void q3_scene_fx(const Q3Scene& scene, DemoFx& fx) {
  // The players for the warps (a corpse is a body of its own, past the clients' numbers).
  fx.game_figures_on = true;
  fx.game_figures.clear();
  fx.game_own = 0;
  fx.game_warps.clear();
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.entity < 0 || fig.entity >= gc::kQ3MaxClients) continue;
    fx.game_figures.push_back({fig.entity + 1, fig.origin, fig.pose.view[1], !fig.pose.dead});
    if (fig.own) fx.game_own = fig.entity + 1;
  }
  for (const Q3SceneShot& shot : scene.shots) {
    if (shot.hook || (!q3_shared_shot(shot.weapon) && !q3_shared_trail(shot.weapon))) continue;
    Missile m;
    m.entity = shot.entity;
    m.origin = shot.origin;
    if (!q3_shared_shot(shot.weapon)) {  // drawn by its own drawer: its trail alone
      m.trail_only = true;
      m.plasma = shot.weapon == gc::kQ3PlasmaGun;
      m.bolt = m.plasma;  // a glowing ball, no nail
      m.bfg = shot.weapon == gc::kQ3Bfg;
      fx.missiles.push_back(m);
      continue;
    }
    m.rocket = true;  // something that explodes
    m.grenade = shot.weapon != gc::kQ3RocketLauncher;
    m.yaw = shot.angles.y;
    fx.missiles.push_back(m);
  }
  // Each missile's stretch since it was last seen (none the frame it is first seen, or when the
  // clock ran back): its bubbles where that was under water.
  for (const Q3SceneShot& shot : scene.shots) {
    if (shot.hook || shot.resting || !bubbles_behind(shot.weapon)) continue;
    const auto seen = fx.game_flown.find(shot.entity);
    const int32_t last =
        seen != fx.game_flown.end() && seen->second <= scene.time_ms ? seen->second : scene.time_ms;
    fx.game_flown[shot.entity] = scene.time_ms;
    if (last == scene.time_ms) continue;
    const Vec3f was =
        ge::shooter::mad(shot.origin, float(last - scene.time_ms) * 0.001f, shot.velocity);
    bubbles_along(was, shot.origin, kQ3MissileBubbleSpace, fx);
  }
  if (fx.game_flown.size() > 256) fx.game_flown.clear();
  // A clock run back past a moment (a seek, not a frame drawn between two): every blast the
  // scene still shows comes again.
  constexpr int32_t kSeekMs = 1000;
  if (fx.game_taken_ms > scene.time_ms + kSeekMs)
    fx.game_taken_ms = std::numeric_limits<int32_t>::min();
  int32_t newest = fx.game_taken_ms;
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.born_ms <= fx.game_taken_ms) continue;
    if (e.from_muzzle) {  // a shot's line from its muzzle: its bubbles under water
      bubbles_along(e.to, e.at, kQ3ShotBubbleSpace, fx);
      newest = std::max(newest, e.born_ms);
    }
    if (e.kind == Q3EffectKind::rail) {
      Effect rail;
      rail.kind = EffectKind::named_trail;
      rail.name = kQ3RailStrand;
      rail.at = e.at;
      rail.end = e.to;
      for (const float c : e.colour)
        rail.colour = rail.colour << 8 | int(std::clamp(c, 0.0f, 1.0f) * 255);
      fx.effects.push_back(rail);
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.kind == Q3EffectKind::blood) {  // a body struck
      Effect blood;
      blood.kind = EffectKind::blood;
      blood.at = e.at;
      fx.effects.push_back(blood);
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.kind == Q3EffectKind::flash && e.owner >= 0) {  // a player arrived or left
      fx.game_warps.push_back({e.owner + 1, e.at, 0, e.number != 0});
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.kind == Q3EffectKind::spread) {  // a shotgun's shot: its pellets as their lines
      q3_pellet_rounds(scene, e, fx);
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.kind != Q3EffectKind::burst) continue;
    bool taken = false;
    if (!std::getenv("GE_OLD_HITS") && !e.ball && !q3_round_name(e.weapon).empty()) {  // TEMP
      // A round's hit on a wall: a bullet's, a nail's, a slug's or a bolt of plasma's strike.
      Effect hit;
      hit.kind = EffectKind::impact;
      hit.at = e.at;
      hit.way = e.facing;
      if (e.from_muzzle) hit.end = e.to;
      hit.round = q3_round_name(e.weapon);
      fx.effects.push_back(hit);
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.mark != Q3Mark::none && !q3_glow_name(e.weapon).empty()) {
      // A slug's, a bolt's or a ball's mark on the wall: the shared glowing melt (r_decals),
      // pressed on the face it stood off.
      Effect glow;
      glow.kind = EffectKind::named;
      glow.name = q3_glow_name(e.weapon);
      glow.at = e.at;
      glow.way = e.facing;
      fx.effects.push_back(glow);
      taken = true;
    }
    if (e.ball && q3_shared_shot(e.weapon)) {
      fx.explosions.push_back(e.at);
      taken = true;
    } else if (!e.ball && q3_shared_hit(e.weapon)) {  // a bullet's hit on a wall
      Effect hit;
      hit.kind = EffectKind::impact;
      hit.at = e.at;
      fx.effects.push_back(hit);
      taken = true;
    }
    if (taken) newest = std::max(newest, e.born_ms);
  }
  fx.game_taken_ms = newest;
  // Each lightning gun firing: its bolt as a held beam (Effect::line, cut at the walls by the
  // shared effects), from its muzzle to the first body it meets but its shooter's, sent anew
  // every few hundredths of a second while it fires.
  constexpr int32_t kBeamResendMs = 30;
  for (const Q3SceneLine& line : scene.lines) {
    if (line.weapon != gc::kQ3LightningGun) continue;
    int32_t& sent = fx.game_beams[line.owner];
    if (scene.time_ms >= sent && scene.time_ms - sent < kBeamResendMs) continue;
    sent = scene.time_ms;
    float reach = 1;
    for (const Q3SceneFigure& body : scene.figures) {
      if (body.client == line.owner || body.pose.dead) continue;
      reach = std::min(
          reach, q3_line_meets_box(line.from, line.to, body.origin, kQ3BodyMins, kQ3BodyMaxs));
    }
    Effect beam;
    beam.kind = EffectKind::beam;
    beam.code = 5;  // the arc gun's bolt
    beam.entity = line.owner + 1;
    beam.line = true;
    beam.at = line.from;
    beam.end = ge::shooter::mad(line.from, reach, line.to - line.from);
    fx.effects.push_back(beam);
  }
  if (fx.game_beams.size() > 256) fx.game_beams.clear();
  // Each shot of a gun that throws cases, once: a flash at the gun's point along the view.
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.fired_ms != 0 || q3_flash_case(fig.weapon, false) == nullptr) continue;
    const int32_t shot = fig.shot_stamp != 0 ? fig.shot_stamp : scene.time_ms;
    int32_t& had = fx.game_shots[fig.entity];
    if (had == shot) continue;
    had = shot;
    const Vec3f view{fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]};
    const Vec3f ahead = ge::shooter::angle_vectors(view).forward;
    Effect flash;
    flash.kind = EffectKind::named;
    flash.flash = fig.weapon;
    flash.at = ge::shooter::mad(fig.origin + Vec3f{0, 0, kGunHigh}, kGunAhead, ahead);
    flash.end = ge::shooter::mad(flash.at, kGunAhead, ahead);
    fx.effects.push_back(flash);
  }
  if (fx.game_shots.size() > 256) fx.game_shots.clear();
}

const Ejection* q3_flash_case(int weapon, bool) {
  if (weapon == gc::kQ3Machinegun) return &kBrass;
  if (weapon == gc::kQ3Shotgun) return &kQ3Pair;
  return nullptr;
}

void q3_effects_frame(const DemoState& s, DemoFx& fx) {
  if (const Q3DemoView* view = q3_demo_view(s); view != nullptr) q3_scene_fx(view->scene, fx);
}

}  // namespace shooters_edge::client
