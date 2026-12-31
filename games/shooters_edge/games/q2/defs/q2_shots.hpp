// QUAKE II'S SHOTS, ONE CODE FOR EVERY RULES THAT FIRE THEM: the lines a trigger's pull sends out,
// what water does to a round, the rail through bodies and the throw of a grenade. Quake II's own
// rules, Quake's and Quake III Arena's (`cr_items q2`) each hand in a HOST, which answers for its
// world, and get the same shot; nothing of a shot is written again beside a game.
//
// A host is a struct with (`Vec` its vector of floats x, y, z with + and * float, `Met` its own
// record of what a line met):
//   Met line(Vec from, Vec to);         a round's line, the shooter left out
//   bool clear(const Met&);             it met nothing
//   Vec end(const Met&);                where it ended
//   float crandom();                    a draw in -1..1 from the rules' stream
//   bool liquid(Vec at);                whether the point is in water, slime or lava
//   Q2Surface<Vec> surface(from, to);   where a line from the dry enters a liquid
//   Q2Axes<Vec> turned(Vec from, to);   the axes looking from one point to another, the look cut
//                                       to whole degrees as the game cuts it (`q2_whole_axes`,
//                                       q2_whole_aim.hpp; a rules package links no sine, so the
//                                       host makes them)
//   void splash(const Q2Surface<Vec>&); void bubbles(Vec from, Vec to);
//   void strike(const Met&, Vec dir);   a round's end: the blow, or the mark on the wall
//   Q2Barrel<Vec> barrel(float turn);   the muzzle and the aim, the view turned `turn` degrees
//   Q2Barrel<Vec> barrel_at(float across, float up);   the same with the muzzle moved there
// and for the rail:
//   bool through(const Met&, Vec dir, Vec& from);   the blow to a body, `from` moved to go on
//                                                    past it; false when the line ends there
//   void rail_end(Vec start, const Met&);           the line drawn, the noise
// A host keeps its own order of blow, mark and noise, its own scoring and its own armour.
//
// ge:summary Quake II's shots as one code over a host: rounds, water, the rail, a grenade's throw
// ge:keywords q2_fire_rounds q2_round q2_rail q2_grenade_throw one-path remix host bullets pellets
// ge:keywords water-turns-bullets te_splash bubbles chaingun super-shotgun muzzle
// ge:skill shooter classic
// ge:test tests/shooters_edge_q2_shots_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/classic/shot_axes.hpp"
#include "shooters_edge/games/q2/defs/q2_arms.hpp"

namespace ge::classic {

template <class Vec>
using Q2Axes = ShotAxes<Vec>;

// Where a shot starts and how it is aimed. `reach_from` is where the shooter's body is: a wall or
// a body between it and the muzzle takes the round.
template <class Vec>
struct Q2Barrel {
  Vec reach_from, start;
  Q2Axes<Vec> aim;
};

enum class Q2Liquid : uint8_t { none, water, slime, lava };

// Where a line enters a liquid (`none`: it stays dry).
template <class Vec>
struct Q2Surface {
  Q2Liquid liquid = Q2Liquid::none;
  Vec at{}, normal{};
};

constexpr const char* q2_splash_effect(Q2Liquid liquid) {
  switch (liquid) {
    case Q2Liquid::water:
      return kQ2SplashWater;
    case Q2Liquid::slime:
      return kQ2SplashSlime;
    case Q2Liquid::lava:
      return kQ2SplashLava;
    case Q2Liquid::none:
      break;
  }
  return nullptr;
}

// The mark a round of weapon `id` leaves on a wall: a pellet's is the smaller and never rings.
constexpr const char* q2_wall_effect(Q2ArmId id) {
  return id == Q2ArmId::shotgun || id == Q2ArmId::super_shotgun ? kQ2HitPellet : kQ2HitBullet;
}

// The muzzle: `forward` and `right` along the view from the eye less 8.
template <class Vec>
constexpr Vec q2_muzzle(Vec origin, float view_height, const Q2Axes<Vec>& view, float forward,
                        float right) {
  return origin + Vec{0, 0, view_height - 8} + view.forward * forward + view.right * right;
}

// A spread end: `wide` across and `high` up at the reach. The draws in a fixed order, across first.
template <class Host, class Vec>
Vec q2_spread_end(Host& h, Vec from, const Q2Axes<Vec>& aim, float wide, float high) {
  const float r = h.crandom() * wide;
  const float u = h.crandom() * high;
  return from + aim.forward * kQ2ShotRange + aim.right * r + aim.up * u;
}

// One round from `start` to `end`, its spread already in, dealt along `dir`. One that meets a
// liquid splashes and takes a new spread, twice as wide as its own (`across`, `up`), about its
// line; one fired from inside a liquid runs straight. Both leave bubbles.
template <class Host, class Vec>
void q2_round_to(Host& h, Vec start, Vec end, Vec dir, float across, float up) {
  auto met = h.line(start, end);
  bool wet = h.liquid(start);
  Vec wet_from = start;
  if (!wet) {
    const Q2Surface<Vec> in = h.surface(start, h.end(met));
    wet = in.liquid != Q2Liquid::none;
    // A start on the surface itself runs straight on.
    if (wet && (in.at.x != start.x || in.at.y != start.y || in.at.z != start.z)) {
      wet_from = in.at;
      h.splash(in);
      met = h.line(in.at, q2_spread_end(h, in.at, h.turned(start, end), across * 2, up * 2));
    }
  }
  h.strike(met, dir);
  if (wet) h.bubbles(wet_from, h.end(met));
}

// One round out of `b`, spread `across` and `up` at its reach about its aim cut to whole degrees,
// so a shot lands up to a degree off the crosshair; the blow is dealt along the aim itself. A
// muzzle past a wall or a body gives that the round, and nothing is drawn for it.
template <class Host, class Vec>
void q2_round(Host& h, const Q2Barrel<Vec>& b, float across, float up) {
  const auto met = h.line(b.reach_from, b.start);
  if (h.clear(met))
    q2_round_to(h, b.start, q2_spread_end(h, b.start, h.turned(Vec{}, b.aim.forward), across, up),
                b.aim.forward, across, up);
  else
    h.strike(met, b.aim.forward);
}

// Every round of one shot of the hitscan weapon `id`: the shotgun's cone, the super shotgun's two
// halves turned apart (`halves` 1: its last shell, straight ahead), the machinegun's round and
// `rounds` of the chaingun, each from a muzzle of its own.
template <class Host>
void q2_fire_rounds(Host& h, Q2ArmId id, int rounds, int halves = 2) {
  switch (id) {
    case Q2ArmId::shotgun: {
      const auto b = h.barrel(0);
      for (int i = 0; i < kQ2ShotgunPellets; i++)
        q2_round(h, b, kQ2ShotgunSpreadH, kQ2ShotgunSpreadV);
      return;
    }
    case Q2ArmId::super_shotgun:
      for (int half = 0; half < halves; half++) {
        const auto b = h.barrel(halves < 2 ? 0 : half == 0 ? -kQ2SuperTurn : kQ2SuperTurn);
        for (int i = 0; i < kQ2SuperHalfPellets; i++)
          q2_round(h, b, kQ2SuperSpreadH, kQ2SuperSpreadV);
      }
      return;
    case Q2ArmId::machinegun: {
      const auto b = h.barrel(0);
      for (int i = 0; i < rounds; i++) q2_round(h, b, kQ2BulletSpreadH, kQ2BulletSpreadV);
      return;
    }
    case Q2ArmId::chaingun:
      for (int i = 0; i < rounds; i++) {
        const float across = kQ2ChainAcross + h.crandom() * kQ2ChainJitter;
        const float up = h.crandom() * kQ2ChainJitter;
        q2_round(h, h.barrel_at(across, up), kQ2BulletSpreadH, kQ2BulletSpreadV);
      }
      return;
    default:
      return;
  }
}

// The rail from `b`: through every body in its line to the first wall, each struck once.
template <class Host, class Vec>
void q2_rail(Host& h, const Q2Barrel<Vec>& b) {
  constexpr int kMostBodies = 64;
  const Vec end = b.start + b.aim.forward * kQ2ShotRange;
  Vec from = b.start;
  for (int n = 0; n < kMostBodies; n++) {
    const auto met = h.line(from, end);
    if (h.through(met, b.aim.forward, from)) continue;
    h.rail_end(b.start, met);
    return;
  }
}

// How a grenade leaves the launcher (or the hand, at its own `speed`): along the aim itself, lofted
// and scattered about the aim cut to whole degrees, up drawn before across.
template <class Host, class Vec>
Vec q2_grenade_throw(Host& h, const Q2Axes<Vec>& aim, float speed) {
  const float up = kQ2GrenadeLift + h.crandom() * kQ2GrenadeScatter;
  const float across = h.crandom() * kQ2GrenadeScatter;
  const Q2Axes<Vec> way = h.turned(Vec{}, aim.forward);
  return aim.forward * speed + way.up * up + way.right * across;
}

// What a rocket's own hit adds to its 100 for a draw `unit` in 0..1: a whole number, 0 to 20.
constexpr int q2_rocket_extra(float unit) {
  const int n = static_cast<int>(unit * static_cast<float>(kQ2RocketExtra + 1));
  return n > kQ2RocketExtra ? kQ2RocketExtra : n;
}

}  // namespace ge::classic
