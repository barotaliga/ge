// What the effects' files share (effects.cpp, effects_q2.cpp): the units, the specks' makers and
// the random helpers both use. Not part of the API: effects.hpp is.
//
// ge:summary The effects' internal speck makers and units shared by their files
// ge:keywords effects internal speck units
// ge:skill render shooter
// ge:test tests/shooters_edge_effects_test.cpp
#pragma once

#include "brush/srgb.hpp"
#include "shooters_edge/app/effects.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/prng.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using ge::render::Particle;

namespace detail::effects {

constexpr double kUnit = 0.025;  // a map unit, m

constexpr float kFall = float(40 * kUnit / ge::render::kGravity);  // 40 units/s^2 of gravity

constexpr float kSpeck = 0.05f;  // a speck across, m: about the classic dot's size

double rnd(Rng& r, double lo, double hi);

int pick(Rng& r, int n);

float grey_of(const float rgb[3]);

Particle at(const double p[3]);

// An unlit speck of palette entry `index`, its colour drifting toward `to`'s grey by e every
// `drift` s (0: steady), alive `life` s.
Particle speck(const double p[3], Palette pal, int index, int to, double drift, double life);

void turn(const float q[4], bool back, const double v[3], double out[3]);

}  // namespace detail::effects

}  // namespace shooters_edge::effects
