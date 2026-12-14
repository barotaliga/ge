// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later): the specks' palette ramps.
// THE CLASSIC LOOK'S SPECKS STEPPED AS QUAKE'S SOFTWARE RENDERER STEPPED THEM. The engine's
// particle pool (render/particles.hpp) flies a speck on the GPU: it fades in and out, its colour
// drifts smoothly toward a grey, and it is drawn as a soft dot. Quake's specks did none of that:
// each was an opaque square of one palette entry, its entry stepped along a ramp at a fixed rate,
// gone at once when its time or its ramp ran out. So in Quake's classic look the effects' specks
// are kept here instead, moved each frame by the classic rules, and handed to the pool as specks
// that live one frame each, square and opaque (world_draw.cpp).
//
// The effects (effects.cpp, effects_q2.cpp's lava_splash, monster_fx.cpp's classic_spit_hit)
// MARK each speck they throw with its classic kind, its place on its ramp, its palette entry and
// its life; every other look reads the speck as it always did (`unmark` clears the mark first).
//
// The kinds and what each frame does to a speck after it is drawn (`dt` the frame's seconds,
// gravity 40 units/s² down):
// - still: moves at its speed, nothing else
// - fire: its ramp (the fire ramp) climbs 5 a second, gone at 6; rises with gravity's pull
// - explode: its ramp (the bright ramp) climbs 10 a second, gone at 8; speeding out (v += 4 v dt),
//   falls
// - explode2: its ramp (the second ramp) climbs 15 a second, gone at 8; slowing (v -= v dt), falls
// - blob: speeding out, falls; blob2: slowing across (not up), falls
// - fall: falls (blood, a gunshot's dust, a teleport's fog)
//
// ge:summary Quake's classic specks stepped frame by frame: palette ramps, gravity, drag, square
// ge:keywords classic-particles specks ramp palette explosion blood square software-renderer
// ge:keywords classic-look mark unmark pt_explode
// ge:skill render shooter
// ge:test tests/shooters_edge_classic_particles_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "render/particles.hpp"

namespace shooters_edge::effects {

enum class ClassicKind : uint8_t { still, fire, explode, explode2, blob, blob2, fall };

// The palette's ramps (indices into the pack's palette): the bright ramp from yellow to a dark
// orange, the second ramp's slower fall, the fire ramp's orange to greys.
inline constexpr int kClassicRamp1[8] = {111, 109, 107, 105, 103, 101, 99, 97};
inline constexpr int kClassicRamp2[8] = {111, 110, 109, 108, 107, 106, 104, 102};
inline constexpr int kClassicRamp3[6] = {109, 107, 6, 5, 4, 3};

// Marks `q` as a classic speck of `kind`, at `ramp` on its ramp (fire, explode, explode2), of
// palette entry `colour`, living `life` s at most. Its place and speed are its own (`q.p`, `q.v`).
void mark_classic(ge::render::Particle& q, ClassicKind kind, double ramp, int colour, double life);
bool is_classic(const ge::render::Particle& q);
// Clears the mark: the speck as every other look flies it.
void unmark_classic(ge::render::Particle& q);

// One speck as the classic rules keep it (engine metres, y up).
struct ClassicSpeck {
  float p[3];
  float v[3];
  float ramp;
  double die;  // the clock it goes at (ClassicParticles::clock)
  uint8_t colour;
  ClassicKind kind;
};

struct ClassicParticles {
  std::vector<ClassicSpeck> live;
  double clock = 0;  // s, advanced by each frame's dt
};

// Takes the marked specks out of `births` into `c` (those left are the pool's as they were).
void take_classic(ClassicParticles& c, std::vector<ge::render::Particle>& births);

// One frame of `dt` s: the clock moves on, the specks whose time is up go, every one left is
// thrown into `out` as a speck the pool shows this frame alone (an opaque square of its palette
// entry when `square`), then each is moved by the classic rules. `palette` the pack's (768 bytes).
void step_classic(ClassicParticles& c, double dt, std::span<const uint8_t> palette,
                  std::vector<ge::render::Particle>& out);

// The opacity a speck is given so the pool's square (drawn at 60 % of it) is opaque.
inline constexpr float kClassicSquareOpacity = 1.0f / 0.6f;

}  // namespace shooters_edge::effects
