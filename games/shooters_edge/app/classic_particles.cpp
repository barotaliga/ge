// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later): the specks' palette ramps.
// The classic look's specks stepped frame by frame (classic_particles.hpp).
//
// ge:summary Quake's classic specks stepped frame by frame: the mark, the rules, the one-frame
// ge:summary specks handed to the pool
// ge:keywords classic-particles specks ramp step_classic take_classic
// ge:skill render shooter
// ge:test tests/shooters_edge_classic_particles_test.cpp
#include "shooters_edge/app/classic_particles.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/app/effects.hpp"

namespace shooters_edge::effects {

namespace {

constexpr double kUnit = 0.025;                 // a map unit, m
constexpr double kClassicGravity = 40 * kUnit;  // m/s² (800 units/s² times the specks' 1/20)
constexpr double kPoolStep = 0.1;               // the pool's longest step, s (prepare_particles)
// A speck handed to the pool for one frame: born a tenth into its life, so the step the pool takes
// before drawing it brings it to 0.65 of it (fully shown: the pool fades only the first tenth and
// the last third), and the next frame's step, if at least 0.64 of this one, ends it.
constexpr double kBornAt = 0.1, kStepShare = 0.55;

// The mark: `hops` below 0 (never so in a thrown speck) names the kind; `accel` carries the ramp,
// the palette entry and the life.
constexpr float kMarkBase = -1;

}  // namespace

void mark_classic(ge::render::Particle& q, ClassicKind kind, double ramp, int colour, double life) {
  q.hops = kMarkBase - static_cast<float>(kind);
  q.accel[0] = static_cast<float>(ramp);
  q.accel[1] = static_cast<float>(colour & 255);
  q.accel[2] = static_cast<float>(life);
}

bool is_classic(const ge::render::Particle& q) { return q.hops <= kMarkBase; }

void unmark_classic(ge::render::Particle& q) {
  if (!is_classic(q)) return;
  q.hops = 0;
  q.accel[0] = q.accel[1] = q.accel[2] = 0;
}

void take_classic(ClassicParticles& c, std::vector<ge::render::Particle>& births) {
  std::erase_if(births, [&](const ge::render::Particle& q) {
    if (!is_classic(q)) return false;
    ClassicSpeck s{};
    for (int k = 0; k < 3; ++k) s.p[k] = q.p[k], s.v[k] = q.v[k];
    s.kind = static_cast<ClassicKind>(std::lround(kMarkBase - q.hops));
    s.ramp = q.accel[0];
    s.colour = static_cast<uint8_t>(q.accel[1]);
    s.die = c.clock + q.accel[2];
    c.live.push_back(s);
    return true;
  });
}

void step_classic(ClassicParticles& c, double dt, std::span<const uint8_t> palette,
                  std::vector<ge::render::Particle>& out) {
  // Paused: the specks handed over last frame are still alive in the pool, unmoved.
  if (dt <= 0) return;
  c.clock += dt;
  // Gone once their time is past (a speck whose time is this very moment is drawn once more).
  std::erase_if(c.live, [&](const ClassicSpeck& s) { return s.die < c.clock; });
  const double life = std::min(dt, kPoolStep) / kStepShare;
  for (const ClassicSpeck& s : c.live) {
    ge::render::Particle q{};
    for (int k = 0; k < 3; ++k) q.p[k] = s.p[k];
    palette_rgb(palette, s.colour, q.tint);
    q.albedo = 0;
    q.kelvin = -1;  // shining: the palette entry as a fullbright texel
    q.life = static_cast<float>(life);
    q.age = static_cast<float>(kBornAt * life);
    q.size = 0.05f;  // the effects' speck: world_draw sizes it by its depth as the classic did
    q.opacity = 1;
    out.push_back(q);
  }
  // Then each moves on by the rules of its kind (the frame's step after it was drawn).
  const double grav = dt * kClassicGravity, dvel = 4 * dt;
  for (ClassicSpeck& s : c.live) {
    for (int k = 0; k < 3; ++k) s.p[k] += static_cast<float>(s.v[k] * dt);
    switch (s.kind) {
      case ClassicKind::still:
        break;
      case ClassicKind::fire:
        s.ramp += static_cast<float>(dt * 5);
        if (s.ramp >= 6)
          s.die = -1;
        else
          s.colour = static_cast<uint8_t>(kClassicRamp3[static_cast<int>(s.ramp)]);
        s.v[1] += static_cast<float>(grav);
        break;
      case ClassicKind::explode:
        s.ramp += static_cast<float>(dt * 10);
        if (s.ramp >= 8)
          s.die = -1;
        else
          s.colour = static_cast<uint8_t>(kClassicRamp1[static_cast<int>(s.ramp)]);
        for (float& v : s.v) v += static_cast<float>(v * dvel);
        s.v[1] -= static_cast<float>(grav);
        break;
      case ClassicKind::explode2:
        s.ramp += static_cast<float>(dt * 15);
        if (s.ramp >= 8)
          s.die = -1;
        else
          s.colour = static_cast<uint8_t>(kClassicRamp2[static_cast<int>(s.ramp)]);
        for (float& v : s.v) v -= static_cast<float>(v * dt);
        s.v[1] -= static_cast<float>(grav);
        break;
      case ClassicKind::blob:
        for (float& v : s.v) v += static_cast<float>(v * dvel);
        s.v[1] -= static_cast<float>(grav);
        break;
      case ClassicKind::blob2:
        s.v[0] -= static_cast<float>(s.v[0] * dvel);  // across: x and z (y is up)
        s.v[2] -= static_cast<float>(s.v[2] * dvel);
        s.v[1] -= static_cast<float>(grav);
        break;
      case ClassicKind::fall:
        s.v[1] -= static_cast<float>(grav);
        break;
    }
  }
}

}  // namespace shooters_edge::effects
