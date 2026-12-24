// HOW FAR A GAME'S LOOPS CARRY, AND THEIR COPIES HEARD AS ONE: the law a classic game's looping
// sounds (a fire, a machine, a rocket's roar) are heard by when it states one
// (client/game_adapter.hpp's `GameAdapter::loops`), and the sum of every copy of one recording.
//
// - THE FALL-OFF: whole within `full_units` of the ear, then down by `fall_per_unit` a unit to
//   nothing at `loop_reach`.
// - THE EARS (`loop_ear`): what is heard is shared between them by the side it comes from, half of
//   1 plus the dot of the way to it with the listener's right to the right ear, the rest to the
//   left; one straight ahead is half in each.
// - THE COPIES (`loop_merge`): the shares of every loop of one recording are summed ear by ear,
// each
//   ear held to `ear_most`, and played as one voice, so a hall of sixty torches takes one voice and
//   sounds from the side most of it is on. Its gain is the two ears' total: 1 is one loop heard
//   whole, and several near are louder than that.
//
// ge:summary How far a classic game's looping sounds carry, and copies of one summed to one voice
// ge:keywords loop-law looping-sounds fall-off full-volume loop-reach merged-loop speaker fire
// ge:keywords loop_ear loop_merge loop_reach ear_most copies torches machines
// ge:skill classic audio
// ge:test tests/shooters_edge_loop_law_test.cpp
#pragma once

#include <algorithm>

namespace ge::classic {

struct LoopLaw {
  double full_units = 80;         // within this a loop is heard whole
  double fall_per_unit = 0.0008;  // how much of it each unit past that takes
  double ear_most = 2;            // the most one ear hears, in whole loops
};

// Where a loop of `law` is gone, in units.
constexpr double loop_reach(const LoopLaw& law) { return law.full_units + 1 / law.fall_per_unit; }

struct LoopEars {
  double left = 0, right = 0;
};

// One loop of volume `volume` (1 whole) `distance` units away, `side` the dot of the way to it with
// the listener's right (-1..1).
inline LoopEars loop_ear(const LoopLaw& law, double volume, double distance, double side) {
  const double past = std::max(0.0, distance - law.full_units);
  const double heard = volume * std::max(0.0, 1 - past * law.fall_per_unit);
  return {heard * 0.5 * (1 - side), heard * 0.5 * (1 + side)};
}

// The one voice of the summed ears: its gain (0 silent) and pan (-1 left .. 1 right).
struct LoopVoice {
  double gain = 0, pan = 0;
};
inline LoopVoice loop_merge(const LoopLaw& law, const LoopEars& sum) {
  const double l = std::min(sum.left, law.ear_most), r = std::min(sum.right, law.ear_most);
  if (l + r <= 0) return {};
  return {l + r, (r - l) / (r + l)};
}

}  // namespace ge::classic
