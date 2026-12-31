// QUAKE III ARENA'S SHOTS, ONE CODE FOR EVERY RULES THAT FIRE THEM: the gauntlet's cut, the
// machinegun's bullet, the shotgun's seeded pattern, the lightning gun's beam and the rail through
// up to four bodies. Quake III Arena's own rules, Quake's and Quake II's (`cr_items q3`) each hand
// in a HOST, which answers for its world, and get the same shot; nothing of a shot is written again
// beside a game. (A missile's launch is `q3_launch`, q3_arms.hpp, for all three as well.)
//
// A host is a struct with (`Met` its own record of what a line met):
//   Met line(from, to);              a shot's line, the shooter left out
//   bool clear(const Met&);          it met nothing a mark stays on
//   bool harms(const Met&);          what it met is harmed by a blow
//   Vec3f bullet_end(float spread);  where a bullet aimed `spread` wide goes (`q3_bullet_end`, or
//                                    `q3_bullet_thrown` in a rules package, which links no sine)
//   int32_t seed();                  0..255, a shotgun's pattern
//   void blast(int32_t seed, Vec3f aim);    the pattern told to who draws it
//   void pellet(const Met&, float points);  a pellet that harms
//   void pellets_land();                    the last pellet is away
//   void strike(const Met&, float points);  a line that harms: its mark and its blow
//   void wall(const Met&);                  its mark on what no blow harms
//   void bolt(Vec3f from, Vec3f end, const Met&);   the lightning drawn (`end`: its full reach)
//   bool through(const Met&, float points, Q3RailLine&);   the rail's blow to a body, its line
//                         moved to go on past it; false when it ends there
//   void rail_end(const Q3RailLine&, const Met&);   its trail and its mark on the wall
// Points are the row's; the host multiplies them (the damage power) and scores them.
//
// ge:summary Quake III Arena's shots as one code over a host: cut, bullet, pellets, beam, rail
// ge:keywords q3_shoot q3_rail q3-rail-line one-path remix host gauntlet machinegun
// ge:keywords shotgun-pattern
// ge:keywords lightning rail-through
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_shots_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_arms.hpp"

namespace ge::classic {

// A rail's line: where its next stretch starts and ends, and where its trail is drawn from.
struct Q3RailLine {
  ge::shooter::Vec3f from, to, drawn_from;
};

// The rail: through up to four bodies, each struck once, to the first thing that stops it.
template <class Host>
void q3_rail(Host& h, ge::shooter::Vec3f muzzle, ge::shooter::Vec3f forward, float points,
             float reach) {
  Q3RailLine rail{muzzle, ge::shooter::mad(muzzle, reach, forward), muzzle};
  decltype(h.line(muzzle, muzzle)) met{};
  for (int bodies = 0; bodies < kQ3RailMaxHits; ++bodies) {
    met = h.line(rail.from, rail.to);
    if (!h.through(met, points, rail)) break;
  }
  h.rail_end(rail, met);
}

// Where a trail that starts at `from` is drawn from: nearer the drawn gun.
inline ge::shooter::Vec3f q3_trail_start(ge::shooter::Vec3f from,
                                         const ge::shooter::ViewAxes& aim) {
  return ge::shooter::mad(ge::shooter::mad(from, kQ3RailTrailBeside, aim.right), kQ3RailTrailBelow,
                          aim.up);
}

// One shot of `arm` from the muzzle, each line, pellet or beam `points` strong. False when it made
// none: the gauntlet's with nothing it can harm in reach, or an arm that throws something.
template <class Host>
bool q3_shoot(Host& h, const Q3Arm& arm, ge::shooter::Vec3f muzzle,
              const ge::shooter::ViewAxes& aim, float points) {
  const auto lands = [&](const auto& met) {
    if (h.clear(met)) return;
    if (h.harms(met))
      h.strike(met, points);
    else
      h.wall(met);
  };
  const ge::shooter::Vec3f ahead = ge::shooter::mad(muzzle, arm.reach, aim.forward);
  switch (arm.shot) {
    case Q3Shot::melee: {
      const auto met = h.line(muzzle, ahead);
      if (h.clear(met) || !h.harms(met)) return false;
      h.strike(met, points);
      return true;
    }
    case Q3Shot::bullet:
      lands(h.line(muzzle, h.bullet_end(arm.spread)));
      return true;
    case Q3Shot::pellets: {
      const ge::shooter::Vec3f event_aim = q3_shot_event_aim(aim.forward);
      const int32_t seed = h.seed();
      h.blast(seed, event_aim);
      for (const ge::shooter::Vec3f& end : q3_pellet_ends(muzzle, event_aim, seed)) {
        const auto met = h.line(muzzle, end);
        if (h.clear(met)) continue;
        if (h.harms(met))
          h.pellet(met, points);
        else
          h.wall(met);
      }
      h.pellets_land();
      return true;
    }
    case Q3Shot::beam: {
      const auto met = h.line(muzzle, ahead);
      h.bolt(muzzle, ahead, met);
      lands(met);
      return true;
    }
    case Q3Shot::rail:
      q3_rail(h, muzzle, aim.forward, points, arm.reach);
      return true;
    default:
      return false;
  }
}

}  // namespace ge::classic
