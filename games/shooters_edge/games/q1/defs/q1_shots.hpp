// QUAKE'S SHOTS, ONE CODE FOR EVERY RULES THAT FIRE THEM: the axe's cut, the shotguns' pellets
// gathered into one blow a body, the lightning's beam and its three damage lines, where a nail and
// a rocket leave and how a grenade is thrown. Quake's own rules, Quake II's and Quake III Arena's
// (`cr_items q1`) each hand in a HOST, which answers for its world, and get the same shot; nothing
// of a shot is written again beside a game.
//
// A host is a struct with (`Vec` its vector of floats x, y, z with + and * float, `Met` its own
// record of what a line met):
//   Met line(Vec from, Vec to);    a shot's line, the shooter left out
//   bool clear(const Met&);        it met nothing
//   int body(const Met&);          what it met that a blow harms (any number not below 0), else -1
//   float crandom();               a draw in -1..1 from the rules' stream
//   void pellet(const Met&, bool harmed);           a pellet's mark: blood, or a hole in a wall
//   void blow(int body, const Met& last, Vec dir, float points);   a shotgun's blow to a body
//   void strike(Q1Strike, const Met&, int body, Vec dir, float points);   the axe's or the beam's:
//                                                                         its mark and its blow
//   void rings(const Met&);        the axe on what no blow harms: its sound and its mark
//   Vec wall(Vec from, Vec to);    where a line that bodies don't stop ends
//   void beam(Vec from, Vec to);   the lightning drawn
// Points are Quake's; the host multiplies them (the quad) and scores them.
//
// ge:summary Quake's shots as one code over a host: axe, pellets, lightning, a grenade's throw
// ge:keywords q1_pellets q1_axe q1_lightning q1_grenade_throw q1_nail_from one-path remix host
// ge:keywords shotgun-blow side-lines axe-cut
// ge:skill shooter classic
// ge:test tests/shooters_edge_q1_shots_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/classic/shot_axes.hpp"
#include "shooters_edge/games/q1/defs/q1_arms.hpp"

namespace ge::classic {

enum class Q1Strike : uint8_t { axe, lightning };

// The point the axe, the nails, the rocket and the lightning leave from: 16 over the origin.
template <class Vec>
constexpr Vec q1_eye(Vec origin) {
  return origin + Vec{0, 0, kQ1EyeLift};
}

// The axe's cut along the view at the moment it lands.
template <class Host, class Vec>
void q1_axe(Host& h, Vec origin, const ShotAxes<Vec>& aim) {
  const Vec from = q1_eye(origin);
  const auto met = h.line(from, from + aim.forward * kQ1AxeReach);
  if (h.clear(met)) return;
  const int body = h.body(met);
  if (body >= 0)
    h.strike(Q1Strike::axe, met, body, aim.forward, kQ1AxeDamage);
  else
    h.rings(met);
}

// A shotgun's blast, `both` barrels of the super shotgun or the shotgun's one, from the gun: 10
// ahead at chest height however the view is pitched. The pellets that meet one body in a row are
// one blow to it.
template <class Host, class Vec>
void q1_pellets(Host& h, Vec origin, const ShotAxes<Vec>& aim, bool both) {
  const int count = both ? kQ1SuperPellets : kQ1ShotgunPellets;
  const float across = both ? kQ1SuperAcross : kQ1ShotgunAcross;
  const float up = both ? kQ1SuperUp : kQ1ShotgunUp;
  Vec from = origin + aim.forward * kQ1PelletForward;
  from.z = origin.z + kQ1PelletLift;
  int struck = -1;
  float summed = 0;
  decltype(h.line(from, from)) last{};
  for (int i = 0; i < count; i++) {
    const float r1 = h.crandom();  // the draws in a fixed order
    const float r2 = h.crandom();
    const Vec way = aim.forward + aim.right * (r1 * across) + aim.up * (r2 * up);
    const auto met = h.line(from, from + way * kQ1PelletReach);
    if (h.clear(met)) continue;
    const int body = h.body(met);
    h.pellet(met, body >= 0);
    if (body < 0) continue;
    if (body != struck) {
      if (summed > 0) h.blow(struck, last, aim.forward, summed);
      struck = body;
      summed = 0;
    }
    last = met;
    summed = summed + kQ1PelletDamage;
  }
  if (summed > 0) h.blow(struck, last, aim.forward, summed);
}

// The lightning: drawn to the first wall 600 away, its damage along a centre line and two side
// lines to each thing they meet, once. The side lines stand off by the beam's own length times 16,
// across it in the plane: so far off on a long beam that only the centre line meets anything there.
template <class Host, class Vec>
void q1_lightning(Host& h, Vec origin, const ShotAxes<Vec>& aim) {
  const Vec from = q1_eye(origin);
  const Vec end = h.wall(from, from + aim.forward * kQ1BeamReach);
  h.beam(from, end);
  const Vec to = end + aim.forward * 4;
  const Vec along = to - from;
  const Vec side{-along.y * 16, along.x * 16, 0};
  const Vec offsets[3] = {Vec{0, 0, 0}, side, Vec{0, 0, 0} - side};
  int met_before[3] = {-1, -1, -1};
  for (int line = 0; line < 3; line++) {
    const auto met = h.line(from + offsets[line], to + offsets[line]);
    if (h.clear(met)) continue;
    const int body = h.body(met);
    if (body < 0 || body == met_before[0] || body == met_before[1]) continue;
    met_before[line] = body;
    h.strike(Q1Strike::lightning, met, body, aim.forward, kQ1BeamDamage);
  }
}

// Where a nail leaves: the super nailgun's (`heavy`) on the aim, the nailgun's from its right
// barrel, then its left (`left`).
template <class Vec>
constexpr Vec q1_nail_from(Vec origin, const ShotAxes<Vec>& aim, bool heavy, bool left) {
  const Vec at = q1_eye(origin);
  return heavy ? at : at + aim.right * (left ? -kQ1NailSide : kQ1NailSide);
}

template <class Vec>
constexpr Vec q1_rocket_from(Vec origin, const ShotAxes<Vec>& aim) {
  return origin + aim.forward * kQ1RocketForward + Vec{0, 0, kQ1EyeLift};
}

// A rocket's own hit, 100 to 120 by a draw in 0..1.
constexpr float q1_rocket_hit(float unit) { return kQ1RocketHit + kQ1RocketHitExtra * unit; }

// A grenade's speed as it leaves the player's middle: lifted and scattered along the view, or on
// a level view (`level`: a pitch of exactly 0) lifted alone.
template <class Host, class Vec>
Vec q1_grenade_throw(Host& h, const ShotAxes<Vec>& aim, bool level) {
  Vec v = aim.forward * kQ1GrenadeSpeed;
  if (level) {
    v.z = kQ1GrenadeLift;
    return v;
  }
  const float r1 = h.crandom();  // the draws in a fixed order
  const float r2 = h.crandom();
  return v + aim.up * kQ1GrenadeLift + aim.right * (r1 * kQ1GrenadeScatter) +
         aim.up * (r2 * kQ1GrenadeScatter);
}

}  // namespace ge::classic
