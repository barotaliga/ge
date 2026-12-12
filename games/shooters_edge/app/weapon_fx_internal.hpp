// What the weapon effects' files share (weapon_fx.cpp, weapon_fx_hits.cpp, weapon_fx_beams.cpp):
// the draws, the particle makers and the colours more than one of them uses. Not part of the API:
// weapon_fx.hpp is.
//
// ge:summary The weapon effects' internal particle makers and colours shared by their files
// ge:keywords weapon-fx internal particles ember puff
// ge:skill render shooter
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#pragma once

#include "shooters_edge/app/weapon_fx.hpp"

#include <algorithm>
#include <cmath>

#include "core/prng.hpp"
#include "render/impact.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using gr::Particle;

namespace detail::weapon_fx {

double rnd(Rng& r, double lo, double hi);

// A direction uniform over the sphere (rejection: no trigonometry, the same bits everywhere).
void unit(Rng& r, double out[3]);

// `d` turned into the half space `n` faces (mirrored off the surface when it points into it).
void away_from(const double n[3], double d[3]);

Particle at(const double p[3]);

void set_v(Particle& q, const double d[3], double speed);

// A glowing ember: `kelvin` at birth, cooling by e every `cool` s.
Particle ember(const double p[3], const double d[3], double speed, double kelvin, double cool,
               double life, Rng& r);

// A puff of smoke that rises a little and spreads as it thins.
Particle puff(const double p[3], double size, double grow, double grey, double opacity, double life,
              const float tint[3], Rng& r);

// A shining speck of `rgb` (linear) at `level` times a white surface's light, fading over `life`.
Particle shine(const double p[3], const float rgb[3], double level, double size, double life,
               Rng& r);

}  // namespace detail::weapon_fx

}  // namespace shooters_edge::effects
