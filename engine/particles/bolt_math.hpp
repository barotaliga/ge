// The little vector arithmetic seeking bolts and their lines share: not for other modules.
//
// ge:summary Vectors, directions across an axis and a hash, for the seeking bolts' two files
// ge:keywords particles seeking-bolt vector across cross unit stir hash
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#pragma once

#include <cmath>
#include <cstdint>

#include "core/prng.hpp"

namespace ge::particles::bolt_math {

inline constexpr double kTurn = 6.28318530717958647692;

struct Vec {
  double x = 0, y = 0, z = 0;
};
inline Vec vec(const double p[3]) { return {p[0], p[1], p[2]}; }
inline void put(double out[3], Vec v) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(Vec a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec cross(Vec a, Vec b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(Vec a) { return std::sqrt(dot(a, a)); }
inline Vec unit(Vec a, Vec otherwise) {
  const double n = length(a);
  return n > 1e-9 ? a * (1 / n) : otherwise;
}
inline double cosine(Vec way, Vec aim) { return dot(unit(way, aim), aim); }

// Two directions across `axis`, the first level.
struct Across {
  Vec side, up;
};
inline Across across(Vec axis) {
  const Vec pole = std::abs(axis.y) > 0.99 ? Vec{0, 0, 1} : Vec{0, 1, 0};
  const Vec side = unit(cross(pole, axis), {1, 0, 0});
  return {side, cross(axis, side)};
}

inline double either_way(core::Rng& r, double most) { return core::range(r, -most, most); }

inline uint32_t stir(uint32_t h) {
  h = (h ^ (h >> 16)) * 0x7feb352du;
  h = (h ^ (h >> 15)) * 0x846ca68bu;
  return h ^ (h >> 16);
}

}  // namespace ge::particles::bolt_math
