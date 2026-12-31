// Team Arena's powers on players and its blasts in the picture (q3_team_arena_looks.hpp).
//
// ge:summary Team Arena's powers on players and its blasts drawn: skulls, sphere, waves, juiced
// ge:keywords q3 team-arena kamikaze-skulls invulnerability-sphere persistent-powerup juiced
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effects_test.cpp
#include "shooters_edge/games/q3/client/q3_team_arena_looks.hpp"

#include <algorithm>
#include <bit>
#include <numbers>

#include "core/libm/libm.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace ca = ge::classic::app;
namespace ba = ge::bsp::app;
namespace mo = ge::morph;
using ge::shooter::Vec3f;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegrees = 180.0f / kPi;

// By `Q3TeamArenaLooks::Part`.
constexpr const char* kModels[] = {
    "models/powerups/scout_player.md3",   "models/powerups/guard_player.md3",
    "models/powerups/doubler_player.md3", "models/powerups/ammo_player.md3",
    "models/powerups/kamikazi.md3",       "models/powerups/trailtest.md3",
    "models/powerups/shield/shield.md3",  "models/weaphits/kamboom2.md3",
    "models/weaphits/kamwave.md3",        "models/powerups/shield/impact.md3",
    "models/powerups/shield/juicer.md3",  "models/powerups/regen.md3",
};

// The persistent power each worn piece shows, in the order of the parts.
constexpr int32_t kWornPowers[] = {gc::kQ3PowerScout, gc::kQ3PowerGuard, gc::kQ3PowerDoubler,
                                   gc::kQ3PowerAmmoRegen};

constexpr int32_t kSphereGrowsMs = 250, kSphereForgotMs = 10000;
// A medkit's cross: from under the waist up through the body in half a second.
constexpr int32_t kCrossRisesMs = 500;
constexpr float kCrossFrom = -24, kCrossRise = 80;
constexpr float kSkullRing = 20;  // how far the skulls circle from the torso, units
constexpr float kSkullTilt = 30;  // how far a circling skull pitches, degrees

float sin_of(float a) { return float(ge::core::libm::sin(double(a))); }
float cos_of(float a) { return float(ge::core::libm::cos(double(a))); }

// The share of a turn a clock has gone round, in 256 steps of `step_ms` each, as an angle.
float turned(int32_t ms, int32_t step_ms, float plus = 0) {
  float a = float((ms / step_ms) & 255) * (2 * kPi) / 255.0f + plus;
  if (a > 2 * kPi) a -= 2 * kPi;
  return a;
}

// Axes from pitch, yaw and roll (forward, left, up), each `scale` long.
mo::TagPose posed(const Vec3f& at, const Vec3f& angles, float scale = 1) {
  const ge::shooter::ViewAxes a = ge::shooter::angle_vectors(angles);
  mo::TagPose p;
  p.origin = {at.x, at.y, at.z};
  p.axis = {{{a.forward.x * scale, a.forward.y * scale, a.forward.z * scale},
             {-a.right.x * scale, -a.right.y * scale, -a.right.z * scale},
             {a.up.x * scale, a.up.y * scale, a.up.z * scale}}};
  return p;
}

// Upright, its left side along `out` (flat), as a skull that faces round its circle.
mo::TagPose facing_round(const Vec3f& at, Vec3f out) {
  out.z = 0;
  ge::shooter::normalize(out);
  mo::TagPose p;
  p.origin = {at.x, at.y, at.z};
  p.axis[1] = {out.x, out.y, 0};
  p.axis[2] = {0, 0, 1};
  p.axis[0] = {out.y, -out.x, 0};  // left across up
  return p;
}

ca::Q3ModelOnFrame on_at(const mo::TagPose& place, const Vec3f& lit) {
  ca::Q3ModelOnFrame on;
  on.place = place;
  on.lit_at = {lit.x, lit.y, lit.z};
  return on;
}

void shade(ca::Q3ModelOnFrame& on, float share) {
  const auto level = uint8_t(std::clamp(share, 0.0f, 1.0f) * 255.0f);
  for (uint8_t& c : on.colour) c = level;
}

// A share 0..1 that is the same for the same place, moment and salt.
float share_of(const Vec3f& at, int32_t ms, uint32_t salt) {
  uint32_t h = uint32_t(ms) * 2246822519u + salt * 3266489917u;
  for (const float v : {at.x, at.y, at.z}) {
    h ^= std::bit_cast<uint32_t>(v);
    h *= 2654435761u;
    h ^= h >> 15;
  }
  return float(h >> 8) / float(1u << 24);
}

}  // namespace

void Q3TeamArenaLooks::read(const ThingsRead& r) {
  Q3ThingSize largest;
  for (size_t n = 0; n < kPartCount; ++n) {
    read_[n] = q3_read_thing(r, kModels[n], parts_[n]);
    if (read_[n]) largest = largest.larger(q3_size_of(parts_[n].model));
  }
  // A frame's worth: a few carriers' skulls and spheres and a few blasts, twice in a mirror.
  constexpr uint32_t kMost = 24;
  room_ = largest.times(2 * kMost);
}

bool Q3TeamArenaLooks::place(const ThingsFrame& f, const ca::Q3FrameEyes& eyes,
                             ca::Q3MeshList& list, const ba::MeshRoom& most, Part part,
                             const ca::Q3ModelOnFrame& on) {
  if (!read_[part]) return false;
  const Q3ThingSize more = q3_size_of(parts_[part].model).times(eyes.through != nullptr ? 2 : 1);
  const ba::MeshRoom now = list.room();
  if (now.meshes + more.meshes > most.meshes || now.vertices + more.vertices > most.vertices ||
      now.indices + more.indices > most.indices) {
    return false;
  }
  ca::Q3ModelOnFrame with = on;
  with.model = &parts_[part].model;
  with.look = &parts_[part].look;
  ca::add_q3_model_by_eye(list, f.map->light_grid, *f.look, with, eyes);
  return true;
}

void Q3TeamArenaLooks::add_around(const ThingsFrame& f, const Q3Scene& scene,
                                  const Q3SceneFigure& fig, const ca::Q3FrameEyes& eyes,
                                  ca::Q3MeshList& list, const ba::MeshRoom& most) {
  if (fig.medkit_ms >= 0 && fig.medkit_ms < kCrossRisesMs) {
    Vec3f at = fig.origin;
    at.z += kCrossFrom + kCrossRise * float(fig.medkit_ms) / float(kCrossRisesMs);
    place(f, eyes, list, most, kMedkit, on_at(posed(at, {}), fig.origin));
  }
  if (!read_[kSphere]) return;
  const int32_t now = scene.time_ms;
  std::erase_if(spheres_, [now](const auto& kept) {
    return kept.second.last_ms > now || now - kept.second.last_ms > kSphereForgotMs;
  });
  const bool up = (fig.powers & 1 << gc::kQ3PowerInvulnerability) != 0;
  if (!up && !spheres_.contains(fig.entity)) return;
  Sphere& sphere = spheres_[fig.entity];
  float size = 1;
  if (up) {
    if (sphere.up_ms < 0 || sphere.up_ms > now) sphere.up_ms = now;
    sphere.last_ms = now;
    if (now - sphere.up_ms < kSphereGrowsMs) size = float(now - sphere.up_ms) / kSphereGrowsMs;
  } else {
    sphere.up_ms = -1;
    const int32_t gone = now - sphere.last_ms;
    if (sphere.last_ms < 0 || gone >= kSphereGrowsMs) return;
    size = float(kSphereGrowsMs - gone) / kSphereGrowsMs;
  }
  ca::Q3ModelOnFrame on = on_at(posed(fig.origin, {}, size), fig.origin);
  place(f, eyes, list, most, kSphere, on);
}

void Q3TeamArenaLooks::add_worn(const ThingsFrame& f, const Q3Scene& scene,
                                const Q3SceneFigure& fig, const mo::TagPose& torso,
                                const ca::Q3FrameEyes& eyes, ca::Q3MeshList& list,
                                const ba::MeshRoom& most) {
  for (size_t n = 0; n < std::size(kWornPowers); ++n) {
    if ((fig.powers & 1 << kWornPowers[n]) == 0) continue;
    ca::Q3ModelOnFrame on = on_at(torso, fig.origin);
    on.shown = fig.own ? 2 : 0;
    place(f, eyes, list, most, Part(kScout + n), on);
  }
  if ((fig.marks & gc::kQ3EfKamikaze) != 0) skulls(f, scene, fig, torso, eyes, list, most);
}

// The kamikaze's skulls round a carrier's torso; one over a dead carrier.
void Q3TeamArenaLooks::skulls(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                              const mo::TagPose& torso, const ca::Q3FrameEyes& eyes,
                              ca::Q3MeshList& list, const ba::MeshRoom& most) {
  const int32_t now = scene.time_ms;
  const Vec3f middle{torso.origin[0], torso.origin[1], torso.origin[2]};
  const auto skull = [&](const mo::TagPose& at, bool trail_flipped) {
    ca::Q3ModelOnFrame on = on_at(at, fig.origin);
    on.shown = fig.own ? 2 : 0;
    place(f, eyes, list, most, kSkull, on);
    if (trail_flipped)
      for (float& v : on.place.axis[1]) v = -v;
    place(f, eyes, list, most, kSkullTrail, on);
  };
  if ((fig.marks & gc::kQ3EfDead) != 0) {
    const float round = turned(now, 7), bob = turned(now, 4);
    const Vec3f out{sin_of(round) * kSkullRing, cos_of(round) * kSkullRing, 0};
    skull(facing_round(middle + Vec3f{out.x, out.y, 15 + sin_of(bob) * 8}, out), false);
    return;
  }
  // The first two cross over and under the torso the opposite ways; the third rings it flat.
  const float a = turned(now, 4);
  const Vec3f one{cos_of(a) * kSkullRing, sin_of(a) * kSkullRing, cos_of(a) * kSkullRing};
  float yaw = a * kDegrees + 90;
  if (yaw > 360) yaw -= 360;
  skull(posed(middle + one, {sin_of(a) * kSkullTilt, yaw, 0}), true);

  const float b = turned(now, 4, kPi);
  const Vec3f two{sin_of(b) * kSkullRing, cos_of(b) * kSkullRing, cos_of(b) * kSkullRing};
  yaw = 360 - b * kDegrees;
  if (yaw > 360) yaw -= 360;
  skull(posed(middle + two, {cos_of(b - kPi / 2) * kSkullTilt, yaw, 0}), false);

  const float c = turned(now, 3, kPi / 2);
  const Vec3f three{sin_of(c) * kSkullRing, cos_of(c) * kSkullRing, 0};
  skull(facing_round(middle + three, three), false);
}

void Q3TeamArenaLooks::add_blasts(const ThingsFrame& f, const Q3Scene& scene,
                                  const ca::Q3FrameEyes& eyes, ca::Q3MeshList& list,
                                  const ba::MeshRoom& most) {
  for (const Q3SceneEffect& e : scene.effects) {
    const float clock = float(e.born_ms) * 0.001f;
    if (e.kind == Q3EffectKind::kamikaze) {
      const auto ms = int32_t(e.age * float(kQ3KamikazeMs));
      const Q3KamikazeLook l = q3_kamikaze_look(ms);
      const auto part = [&](Part which, float scale, float fade, const Vec3f& angles) {
        if (!(scale > 0)) return;
        ca::Q3ModelOnFrame on = on_at(posed(e.at, angles, scale), e.at);
        on.clock_from = clock;
        shade(on, fade);
        place(f, eyes, list, most, which, on);
      };
      part(kWave, l.wave, l.wave_fade, {});
      part(kBall, l.ball, l.ball_fade, {});
      // The second wave is turned at random, the same for the same blast.
      const Vec3f tumble{share_of(e.at, e.born_ms, 1) * 360, share_of(e.at, e.born_ms, 2) * 360,
                         share_of(e.at, e.born_ms, 3) * 360};
      part(kWave, l.wave2, l.wave2_fade, tumble);
    } else if (e.kind == Q3EffectKind::shield_hit) {
      ca::Q3ModelOnFrame on = on_at(posed(e.at, e.angles), e.at);
      on.clock_from = clock;
      place(f, eyes, list, most, kHit, on);
    } else if (e.kind == Q3EffectKind::juiced) {
      const Q3JuicedLook l = q3_juiced_look(int32_t(e.age * float(kQ3JuicedMs)));
      mo::TagPose at = posed(e.at, {});
      at.axis[0][0] = at.axis[1][1] = l.wide;
      at.axis[2][2] = l.tall;
      ca::Q3ModelOnFrame on = on_at(at, e.at);
      on.clock_from = clock;
      place(f, eyes, list, most, kJuiced, on);
    }
  }
}

}  // namespace shooters_edge::client
