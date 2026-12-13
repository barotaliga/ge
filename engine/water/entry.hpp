// A BODY THROUGH THE SURFACE (docs/water.md § Wakes): what a body falling in does to the water,
// sized by the body itself, its mass, its volume (so its density), its footprint and how fast
// it comes in, and cheap enough to set off for every body a player sees: nothing is stepped on
// a grid; the surface's answer is one ring (wake.hpp) and the spray is particles.
//
// The model, from the body's kinetic energy E = 1/2 m v^2 at the surface (v its speed down
// through it):
// - THE CRATER. The water dug out of a hemisphere of radius R and lifted to the surface stores
//   pi rho g R^4 / 4; a share `kCraterShare` of E goes into it (the rest into the spray, the
//   sound and the water's own motion), so R = (4 share E / (pi rho g))^(1/4), never narrower
//   than the body's footprint. Its depth is 0.6 R for a body as dense as the water, deeper for a
//   denser one (it carries on down), shallower for a lighter one (it bobs up), as the square
//   root of the density ratio between a half and one and a half. A 90 kg player in his gear
//   (0.088 m^3, 1.8 m tall) jumping in off a metre and a half (5.4 m/s) opens one about a metre
//   across and 0.3 m deep, closing in under half a second, its jet after it a fifth of a metre
//   high over the surface (the thin column of drops thrown up with it goes higher).
// - THE RING: the waves the crater sends out are the far field of the water it pushed aside,
//   a share `kWaveShare` of the cavity's volume (2/3 pi R^2 x its depth; the rest goes up the jet
//   and into the churn), set off over a SHARP-EDGED source as wide as the crater (wake.hpp's
//   `edge`): the rim's sharp edge sends a train of many crests, the long ones ahead and ever
//   shorter ones behind, not the one smooth swell a soft source makes. A heavier or faster body
//   throws longer, higher waves, a pebble short ripples.
// - THE SPRAY (`Entry::drops`, `Entry::speed`): a crown of drops round the crater's rim thrown
//   up and out at up to 0.8 of the entry speed (eight drops a joule's square root, 24 to 900), and,
//   as the crater closes (`Entry::jet_at`), the jet's column of drops straight up at half the
//   entry speed.
// - MOVING ACROSS THE SURFACE (a running jump, a dive, a stone thrown): the body pushes the water
//   ahead of it instead of only dropping into it. Its angle off the vertical, a, leans the ring
//   (wake.hpp) by kLeanMost sin a toward where it is going: the rim and the crown piled up ahead,
//   the waves ahead higher and those behind lower. The crater is drawn out along the run by what
//   the body covers under the surface while it is open (kReachShare of its speed across over
//   that time, at most kReachMost crater radii), and the crown's drops are flung on forward
//   (`Entry::ahead`). The crater's size still comes from the speed down; the drops count the
//   whole energy. The player's running jump off the bank (10 m/s across, 10.8 m/s down) leans
//   his splash by a half and draws his crater out to about 2.5 m by 1.4.
// A body coming out of the water (`leaving`) sets off a ring of its volume's share alone and a
// curtain of drops falling off it, no crater.
//
// ge:summary A body through the surface: the crater, the ring and the spray by its mass and speed
// ge:keywords water entry splash crater cavity jet worthington body mass density footprint
// ge:keywords kinetic-energy crown spray entry_of jump-in dive cannonball oblique running-jump
// ge:keywords lean bow
// ge:skill water
// ge:test tests/water_entry_test.cpp
#pragma once

#include "water/wake.hpp"

namespace ge::water {

inline constexpr double kCraterShare = 0.35;  // of the entry's kinetic energy down
inline constexpr double kLeanMost = 0.75;     // the lean of a body skimming in flat
inline constexpr double kReachShare = 0.4;    // of the distance run across while the crater is open
inline constexpr double kReachMost = 1.5;     // crater radii the cavity is drawn out at most
inline constexpr double kWaveShare = 0.3;     // of the cavity's water the far-field waves carry

// The body going through the surface.
struct Entrant {
  double mass = 90;               // kg, with what it carries
  double volume = 0.088;          // m^3 (mass / volume is its density)
  double footprint = 0.15;        // m^2: its section in the plane of the surface as it goes in
  double x = 0, y = 0, z = 0;     // where it crosses the surface, m
  double vx = 0, vy = 0, vz = 0;  // its velocity, m/s (vy < 0 going in)
  bool leaving = false;           // coming out of the water rather than going in
};

// What the water does about it.
struct Entry {
  Ring ring;             // the waves and, going in, the crater (set off at `ring.t0`)
  double energy = 0;     // J: the body's kinetic energy at the surface
  double radius = 0;     // m: the crater's
  int drops = 0;         // the crown's drops (going in) or the curtain's (leaving)
  double speed = 0;      // m/s: the fastest drop's, up and out
  double ahead = 0;      // m/s: the most a crown's drop is flung on along the run
  double jet_at = 0;     // s after t0: the crater closed and the jet thrown up (0: none)
  double jet_speed = 0;  // m/s: the jet's
  double y = 0;          // the surface's height, m
};

// The water's answer to `body` crossing the surface of `water_body` (its density `rho`) at `t`.
Entry entry_of(const Entrant& body, int water_body, double t, double rho = 1000);

}  // namespace ge::water
