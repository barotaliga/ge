// QUAKE'S STATIC LOOPS (both Quake and QuakeWorld, always, as their own mixer does): the level's
// static sounds playing ONE file are heard as one voice. Each source's ears by Quake's law
// (`q1_static_ear`): its volume times the fall-off (1 - distance × attenuation / 1000, no near
// zone), the right ear times 1 plus its side and the left 1 minus it (so a source square to one
// side is twice as loud in that ear); the ears summed, each held to 1 (a centred source at full
// volume), and the voice's gain their mean and its pan their balance (`q1_static_merge`).
//
// ge:summary Quake's looped static sounds of one file merged into one voice: the ears and the mix
// ge:keywords q1 static-sounds q1_static_ear q1_static_merge merged-loop looped-sounds
// ge:skill classic audio
// ge:test tests/classic_q2_footsteps_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <algorithm>

namespace ge::classic {

// One static source's two ears.
struct Q1Ears {
  double left = 0, right = 0;
};

// The merged voice: its gain (0..1, 0 silent) and pan (-1 left .. 1 right).
struct Q1Merged {
  double gain = 0, pan = 0;
};

// One static source's ears: `volume` (0..1), `distance` units, `side` -1..1, `attenuation` the
// protocol's factor (3 static).
inline Q1Ears q1_static_ear(double volume, double distance, double side, double attenuation) {
  const double v = volume * std::max(0.0, 1 - distance * attenuation / 1000);
  return {v * (1 - side), v * (1 + side)};
}

// The merged voice of the summed ears: each held to 1, the gain their mean.
inline Q1Merged q1_static_merge(Q1Ears sum) {
  const double l = std::min(sum.left, 1.0), r = std::min(sum.right, 1.0);
  if (l + r <= 0) return {};
  return {(l + r) / 2, (r - l) / (r + l)};
}

}  // namespace ge::classic
