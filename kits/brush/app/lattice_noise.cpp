// The noise's tables made once from their seed, and the field read between its points
// (lattice_noise.hpp).
//
// ge:summary The noise's tables from their seed, and the field blended between its sixteen points
// ge:keywords noise lattice-noise noise_at gnu_draws additive-feedback seed tables
// ge:skill brush render
// ge:test tests/brush_lattice_noise_test.cpp
#include "brush/app/lattice_noise.hpp"

#include <array>
#include <cmath>
#include <vector>

namespace ge::brush::app {
namespace {

// GNU's generator: each draw the sum of the ones 3 and 31 back, from 31 numbers grown out of the
// seed by a multiplier; the first 310 sums are thrown away and a draw's lowest bit is dropped.
std::vector<uint32_t> gnu_draws(uint32_t seed, size_t count) {
  constexpr size_t kLong = 31, kShort = 3, kThrown = 310;
  constexpr size_t kFirst = kLong + kShort;  // the grown numbers, then the first three again
  std::vector<uint32_t> sums(kFirst + kThrown + count);
  sums[0] = seed;
  for (size_t i = 1; i < kLong; ++i)
    sums[i] = uint32_t(uint64_t(sums[i - 1]) * 16807u % 2147483647u);
  for (size_t i = kLong; i < kFirst; ++i) sums[i] = sums[i - kLong];
  for (size_t i = kFirst; i < sums.size(); ++i) sums[i] = sums[i - kLong] + sums[i - kShort];
  std::vector<uint32_t> out(count);
  for (size_t i = 0; i < count; ++i) out[i] = sums[kFirst + kThrown + i] >> 1;
  return out;
}

LatticeNoise made() {
  constexpr float kMost = 2147483648.0f;  // the largest draw, as a float
  const std::vector<uint32_t> draws = gnu_draws(1001, size_t(kLatticePlaces) * 2);
  LatticeNoise out;
  for (size_t i = 0; i < size_t(kLatticePlaces); ++i) {
    out.value[i] = float(double(float(draws[i * 2]) / kMost) * 2.0 - 1.0);
    out.order[i] = uint32_t(float(draws[i * 2 + 1]) / kMost * 255.0f);
  }
  return out;
}

float between(float a, float b, float part) { return a * (1.0f - part) + b * part; }

}  // namespace

const LatticeNoise& lattice_noise() {
  static const LatticeNoise field = made();
  return field;
}

float noise_at(float x, float y, float z, float t) {
  const LatticeNoise& field = lattice_noise();
  const std::array<float, 4> at = {t, z, y, x};
  std::array<int32_t, 4> low{};
  std::array<float, 4> part{};
  for (size_t a = 0; a < 4; ++a) {
    const float whole = std::floor(at[a]);
    low[a] = int32_t(whole);
    part[a] = at[a] - whole;
  }
  // The sixteen points round it, a bit an axis (the time the highest), then halved axis by axis,
  // x first.
  std::array<float, 16> near{};
  for (uint32_t corner = 0; corner < 16; ++corner) {
    uint32_t place = 0;
    for (uint32_t a = 0; a < 4; ++a) {
      const uint32_t step = uint32_t(low[a]) + ((corner >> (3 - a)) & 1u);
      place = field.order[(step + place) & uint32_t(kLatticePlaces - 1)];
    }
    near[corner] = field.value[place];
  }
  for (size_t a = 4, left = 8; a-- > 0; left /= 2)
    for (size_t k = 0; k < left; ++k) near[k] = between(near[k * 2], near[k * 2 + 1], part[a]);
  return near[0];
}

}  // namespace ge::brush::app
