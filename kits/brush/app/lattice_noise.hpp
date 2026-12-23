// THE NOISE A MATERIAL'S SCRIPT NAMES: a light that flickers (`rgbGen wave noise`) and a cloth
// whose shine crawls (`deformVertexes normal`) both read one field of values over space and time.
// The field is Quake III Arena's own, to the number, so a flicker is as bright at a moment and a
// flag shines at a spot as they do in the game.
//
// - A value from -1 to 1 lies at every whole point of (x, y, z, t); between them it is blended in
//   straight lines, so it turns a corner at each whole point.
// - Which value lies where is a walk through 256 places, `order`, one axis a step: the time first,
//   then z, y and x. The field so repeats every 256 along each axis.
// - The 256 values and places come out of the C library's generator seeded with 1001, a value
//   and a place in turn. C leaves the generator to the library, so the game's builds differ; this
//   is GNU's (`gnu_draws`), which its Linux build ran on and which the comparison runs on.
//
//   float glow = 0.75f + 0.25f * noise_at(0, 0, 0, seconds * 10);
//   const LatticeNoise& field = lattice_noise();   // its tables, as material.wgsl binds them
//
// ge:summary The noise a material's script names: one field over space and time, on CPU and GPU
// ge:keywords noise lattice-noise noise_at lattice_noise wave-noise flicker rgbgen deform normal
// ge:keywords flag banner shine crawl permutation gnu rand seed 1001
// ge:skill brush render
// ge:test tests/brush_lattice_noise_test.cpp
#pragma once

#include <cstdint>

namespace ge::brush::app {

inline constexpr int kLatticePlaces = 256;

// The field's tables. A plain block of 4-byte numbers: uploaded as it is.
struct LatticeNoise {
  float value[kLatticePlaces];
  uint32_t order[kLatticePlaces];
};

const LatticeNoise& lattice_noise();

float noise_at(float x, float y, float z, float t);

}  // namespace ge::brush::app
