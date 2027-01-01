// Quake III's rockets, grenades and blasts added to a demo's effects (q3_demo_fx.hpp).
//
// ge:summary q3_demo_fx: the scene's rockets, grenades and new blasts into the shared effects
// ge:keywords q3 effects_frame q3_scene_fx shared-effects rocket grenade blast
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_demo_fx_test.cpp
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"

#include <algorithm>
#include <limits>

#include "shooter/vec.hpp"
#include "shooters_edge/client/held/fuse.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"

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
    case gc::kQ3Bfg:
      return "round.great";
    default:
      return {};
  }
}

bool q3_shared_shot(int32_t weapon) {
  return weapon == gc::kQ3RocketLauncher || weapon == gc::kQ3GrenadeLauncher ||
         weapon == gc::kQ3ProxLauncher;
}

bool q3_shared_blast(int32_t weapon) { return q3_shared_shot(weapon) || weapon == gc::kQ3Bfg; }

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

bool q3_worn_fx(const server::Q3Wear* wear) {
  return wear != nullptr && !wear->by_row && (wear->id == "q1" || wear->id == "q2");
}

bool q3_worn_fx(const server::Q3Wear* wear, int32_t weapon) {
  return q3_worn_fx(wear) && weapon > gc::kQ3WeaponNone && weapon < gc::kQ3WeaponCount &&
         wear->arm[size_t(weapon)] != nullptr;
}

namespace {

// QUAKE'S AND QUAKE II'S WEAPONS WORN (q3_worn_fx), told as their own games tell them: Quake's by
// its temporary entities, Quake II's by its (their kind bytes, with the specks of each hit).

constexpr int kQ1PlayerBolt = 6;
constexpr int kQ2Gunshot = 0, kQ2Pellet = 4;
constexpr uint8_t kQ2RocketBlast = 7, kQ2GrenadeBlast = 8, kQ2BallBlast = 20, kQ2BigBlast = 21;
constexpr int kQ2GunshotSpecks = 40, kQ2PelletSpecks = 20, kQ2BloodSpecks = 60;
constexpr int kQ2BloodColour = 0xe8;

// Who stands with his gun at `muzzle`: the weapon he holds, 0 with nobody near it.
int32_t weapon_at(const Q3Scene& scene, const Vec3f& muzzle) {
  int32_t held = 0;
  float nearest = 96;  // units: a body's height and a step
  for (const Q3SceneFigure& fig : scene.figures)
    if (const float off = ge::shooter::length(fig.origin - muzzle); off < nearest)
      held = fig.weapon, nearest = off;
  return held;
}

// Flames off each burning body (`kQ3EfAlight`), told ten times a second as the other games' rules
// tell theirs.
void bodies_alight(const Q3Scene& scene, DemoFx& fx) {
  constexpr int32_t kResendMs = 100;
  constexpr float kMiddle = 4;  // units: a standing body's middle over its origin
  for (const Q3SceneFigure& fig : scene.figures) {
    if ((fig.marks & gc::kQ3EfAlight) == 0 || fig.pose.dead) continue;
    int32_t& sent = fx.game_alight[fig.entity];
    if (scene.time_ms >= sent && scene.time_ms - sent < kResendMs) continue;
    sent = scene.time_ms;
    Effect flames;
    flames.kind = EffectKind::named;
    flames.name = "ge_burning";
    flames.at = fig.origin + Vec3f{0, 0, kMiddle};
    fx.effects.push_back(flames);
  }
}

// Whether the bolt `shot` is the blaster's, whose bolts alone leave specks behind them (the
// hyperblaster's fly as the same ball): by the gun held where it was first seen.
bool blasters_bolt(const Q3Scene& scene, const Q3SceneShot& shot, DemoFx& fx) {
  constexpr int32_t kGoneMs = 500;  // an entity's number is another shot's after this long
  const auto [it, fresh] = fx.game_bolts.try_emplace(shot.entity);
  DemoFx::GameBolt& bolt = it->second;
  const int32_t since = scene.time_ms - bolt.seen_ms;
  if (fresh || since < 0 || since > kGoneMs)
    bolt.streak = weapon_at(scene, shot.origin) == gc::kQ3Gauntlet;
  bolt.seen_ms = scene.time_ms;
  return bolt.streak;
}

Missile worn_missile(const Q3Scene& scene, const Q3SceneShot& shot, DemoFx& fx) {
  Missile m;
  m.worn = true;
  m.entity = shot.entity;
  m.origin = shot.origin;
  m.yaw = shot.angles.y;
  m.grenade = shot.weapon == gc::kQ3GrenadeLauncher;
  m.rocket = m.grenade || shot.weapon == gc::kQ3RocketLauncher;
  if (m.rocket || scene.wear->id != "q2") return m;  // else Quake's nail
  m.bfg = shot.weapon == gc::kQ3Bfg;
  m.bolt = !m.bfg;
  m.streak = m.bolt && blasters_bolt(scene, shot, fx);
  return m;
}

// A burst the scene shows, of a worn weapon.
void worn_burst(const Q3Scene& scene, const Q3SceneEffect& e, DemoFx& fx) {
  const bool q2 = scene.wear->id == "q2";
  const auto blast = [&](uint8_t code) {
    fx.explosions.push_back(e.at);
    fx.explosion_codes.resize(fx.explosions.size());
    fx.explosion_codes.back() = kWornBlast | code;
  };
  Effect hit;
  hit.worn = true;
  hit.at = e.at;
  hit.end = e.from_muzzle ? e.to : e.at;
  hit.way = e.facing;
  switch (e.weapon) {
    case gc::kQ3RocketLauncher:
      return blast(q2 ? kQ2RocketBlast : 0);
    case gc::kQ3GrenadeLauncher:
      return blast(q2 ? kQ2GrenadeBlast : 0);
    case gc::kQ3Bfg:
      blast(kQ2BallBlast);
      return blast(kQ2BigBlast);
    case gc::kQ3Railgun:
    case gc::kQ3LightningGun:
      if (!e.from_muzzle) return;  // the line's own end: it leaves nothing more
      break;                       // a round of the chaingun's or the shotgun's
    case gc::kQ3PlasmaGun:
      if (q2) {
        hit.kind = EffectKind::named;
        hit.name = "te_blaster";
      } else {
        hit.kind = EffectKind::spike;
      }
      fx.effects.push_back(hit);
      return;
    default:
      break;
  }
  hit.kind = EffectKind::impact;
  if (q2) {
    const bool pellet = e.from_muzzle && weapon_at(scene, e.to) == gc::kQ3Shotgun;
    hit.code = pellet ? kQ2Pellet : kQ2Gunshot;
    hit.q2_specks = pellet ? kQ2PelletSpecks : kQ2GunshotSpecks;
  }
  fx.effects.push_back(hit);
}

// The blood of a body struck, as the worn game throws it.
void worn_blood(const Q3Scene& scene, const Q3SceneEffect& e, Effect& blood) {
  blood.worn = true;
  if (scene.wear->id != "q2") return;
  blood.code = 1;
  blood.q2_specks = kQ2BloodSpecks;
  blood.colour = kQ2BloodColour;
  blood.way = e.from_muzzle ? e.to - e.at : e.facing;
  ge::shooter::normalize(blood.way);
}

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

// How far along `from` to `to` the first living body but `owner`'s stands: 1, none.
float body_reach(const Q3Scene& scene, const Vec3f& from, const Vec3f& to, int32_t owner) {
  float reach = 1;
  for (const Q3SceneFigure& body : scene.figures) {
    if (body.client == owner || body.pose.dead) continue;
    reach = std::min(reach, q3_line_meets_box(from, to, body.origin, kQ3BodyMins, kQ3BodyMaxs));
  }
  return reach;
}

// OUR POWER SAW HELD OUT (`sv_wear se`), sent as the line of its reach every tenth of a second
// while its trigger is held: a bite where that meets a wall (the shared effects cut the line there)
// and nothing in the open. A body in the way bleeds by the game's own hits.
void saws_held(const Q3Scene& scene, DemoFx& fx) {
  constexpr int32_t kBiteMs = 100;
  if (scene.wear == nullptr || scene.wear->own[size_t(gc::kQ3Gauntlet)].empty()) return;
  for (const Q3SceneFigure& fig : scene.figures) {
    if (!fig.firing || fig.pose.dead || fig.weapon != gc::kQ3Gauntlet) continue;
    int32_t& bit = fx.game_saws[fig.entity];
    if (scene.time_ms >= bit && scene.time_ms - bit < kBiteMs) continue;
    bit = scene.time_ms;
    const Vec3f view{fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]};
    const Vec3f eye = fig.origin + Vec3f{0, 0, kGunHigh};
    const Vec3f end = ge::shooter::mad(eye, scene.wear->arm[size_t(gc::kQ3Gauntlet)]->reach,
                                       ge::shooter::angle_vectors(view).forward);
    if (body_reach(scene, eye, end, fig.client) < 1) continue;
    Effect bite;
    bite.kind = EffectKind::impact;
    bite.line = true;
    bite.round = "round.saw";
    bite.end = eye;
    bite.at = end;
    fx.effects.push_back(bite);
  }
  if (fx.game_saws.size() > 256) fx.game_saws.clear();
}

}  // namespace

void q3_pellet_rounds(const Q3Scene& scene, const Q3SceneEffect& spread, DemoFx& fx) {
  for (const Vec3f& end : gc::q3_pellet_ends(spread.at, spread.to, spread.number)) {
    // To the first body, else the open: the walls are the shared effects' to find (Effect::line).
    const float reach = body_reach(scene, spread.at, end, spread.owner);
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
  fx.game_wear = q3_worn_fx(scene.wear) ? scene.wear->id : std::string_view{};
  fx.game_figures_on = true;
  fx.game_figures.clear();
  fx.game_own = 0;
  fx.game_warps.clear();
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.entity < 0 || fig.entity >= gc::kQ3MaxClients) continue;
    fx.game_figures.push_back({fig.entity + 1, fig.origin, fig.pose.view[1], !fig.pose.dead});
    if (fig.own) fx.game_own = fig.entity + 1;
  }
  fx.hooks.clear();
  for (const Q3SceneShot& shot : scene.shots) {
    if (shot.hook) fx.hooks.push_back({shot.owner + 1, shot.origin});
    if (!shot.hook && q3_worn_fx(scene.wear, shot.weapon)) {
      fx.missiles.push_back(worn_missile(scene, shot, fx));
      continue;
    }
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
    if (scene.wear != nullptr && shot.weapon == gc::kQ3GrenadeLauncher &&
        !scene.wear->own[size_t(shot.weapon)].empty()) {  // our bomb: its fuse burns
      m.fuse = true;
      m.fuse_at = fuse_end(shot.origin, shot.angles, false);
    }
    fx.missiles.push_back(m);
  }
  // Quake II's grapple (classic remix): its cable, told anew each frame.
  for (const Q3SceneLine& line : scene.lines) {
    if (!line.cable) continue;
    Effect cable;
    cable.kind = EffectKind::named_trail;
    cable.name = kHookCable;
    cable.entity = line.owner + 1;
    cable.at = line.from;
    cable.end = line.to;
    fx.effects.push_back(cable);
  }
  if (fx.game_bolts.size() > 256) fx.game_bolts.clear();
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
    if (e.kind == Q3EffectKind::rail && q3_worn_fx(scene.wear, e.weapon)) {
      if (scene.wear->id == "q2") {  // Quake's slot fires nails
        Effect rail;
        rail.worn = true;
        rail.kind = EffectKind::named_trail;
        rail.name = "te_railtrail";
        rail.at = e.at;
        rail.end = e.to;
        rail.entity = e.owner + 1;
        fx.effects.push_back(rail);
      }
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.kind == Q3EffectKind::rail) {
      Effect rail;
      rail.kind = EffectKind::named_trail;
      rail.name = kQ3RailStrand;
      rail.at = e.at;
      rail.end = e.to;
      rail.entity = e.owner + 1;  // it leaves the gun his figure holds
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
      if (q3_worn_fx(scene.wear)) worn_blood(scene, e, blood);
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
    if (q3_worn_fx(scene.wear, e.weapon)) {
      worn_burst(scene, e, fx);
      newest = std::max(newest, e.born_ms);
      continue;
    }
    if (e.ball && q3_shared_blast(e.weapon)) {  // a rocket's, a grenade's or the BFG's blast
      fx.explosions.push_back(e.at);
      fx.explosion_codes.resize(fx.explosions.size());
      if (e.weapon == gc::kQ3Bfg) fx.explosion_codes.back() = kQ3PlasmaBlast;
      newest = std::max(newest, e.born_ms);
    }
    if (!q3_round_name(e.weapon).empty() && (!e.ball || e.mark != Q3Mark::none)) {
      // A round's hit on a wall: a bullet's, a nail's, a slug's or a bolt of plasma's strike, or
      // the BFG's ball's.
      Effect hit;
      hit.kind = EffectKind::impact;
      hit.at = e.at;
      hit.way = e.facing;
      if (e.from_muzzle) hit.end = e.to;
      hit.round = q3_round_name(e.weapon);
      fx.effects.push_back(hit);
      newest = std::max(newest, e.born_ms);
    }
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
    if (line.fire) {  // the shared thrown fire, told as every game's rules tell it
      Effect stream;
      stream.kind = EffectKind::named_trail;
      stream.name = "ge_flame";
      stream.entity = line.owner + 1;
      stream.line = true;
      stream.at = line.from;
      stream.end = line.to;
      fx.effects.push_back(stream);
      continue;
    }
    const float reach = body_reach(scene, line.from, line.to, line.owner);
    Effect beam;
    beam.kind = EffectKind::beam;
    beam.worn = q3_worn_fx(scene.wear, line.weapon);
    beam.code = beam.worn ? kQ1PlayerBolt : 5;  // the arc gun's bolt
    beam.entity = line.owner + 1;
    beam.line = true;
    beam.at = line.from;
    beam.end = ge::shooter::mad(line.from, reach, line.to - line.from);
    fx.effects.push_back(beam);
  }
  if (fx.game_beams.size() > 256) fx.game_beams.clear();
  saws_held(scene, fx);
  bodies_alight(scene, fx);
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

void q3_missiles_at(const DemoState& drawn, std::span<Missile> missiles) {
  const Q3DemoView* view = q3_demo_view(drawn);
  if (view == nullptr) return;
  for (Missile& m : missiles)
    for (const Q3SceneShot& shot : view->scene.shots) {
      if (shot.entity != m.entity || shot.hook) continue;
      m.origin = shot.origin;
      m.yaw = shot.angles.y;
      if (m.fuse) m.fuse_at = fuse_end(shot.origin, shot.angles, false);
      break;
    }
}

}  // namespace shooters_edge::client
