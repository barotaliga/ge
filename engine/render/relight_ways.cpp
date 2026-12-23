// The cells of the folded sphere and the cones laid over them (render/relight_ways.hpp).
//
// ge:summary The folded sphere's cells: their middles and spread, a cone marked over them
// ge:keywords relight figure shadow octahedral direction-map cell mask cone cull
// ge:skill render
// ge:test tests/render_relight_ways_test.cpp
#include "render/relight_ways.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ge::render {
namespace {

// Each cell: its middle's way, and the cosine and sine of the widest angle from there to its rim.
struct Cells {
  std::array<float, kRelightWays> x, y, z, spread_cos, spread_sin;
};

// The way a place on the square stands for, both -1..1.
std::array<double, 3> unfold(double a, double b) {
  std::array<double, 3> w{a, b, 1 - std::fabs(a) - std::fabs(b)};
  if (w[2] < 0) {
    w[0] = std::copysign(1 - std::fabs(b), a);
    w[1] = std::copysign(1 - std::fabs(a), b);
  }
  const double unit = 1 / std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
  for (double& k : w) k *= unit;
  return w;
}

Cells make_cells() {
  Cells c;
  constexpr double wide = 2.0 / kRelightWaySide;
  constexpr int steps = 8;  // a side of a cell, looked at for how far it reaches
  for (uint32_t i = 0; i < kRelightWays; i++) {
    const uint32_t column = i % kRelightWaySide, row = i / kRelightWaySide;
    const double a = -1 + wide * column, b = -1 + wide * row;
    const auto mid = unfold(a + wide / 2, b + wide / 2);
    double least = 1;
    for (int s = 0; s <= steps; s++)
      for (int t = 0; t <= steps; t++) {
        const auto w = unfold(a + wide * s / steps, b + wide * t / steps);
        least = std::min(least, mid[0] * w[0] + mid[1] * w[1] + mid[2] * w[2]);
      }
    least -= 0.001;  // what lies between the places looked at, and the shader's rounding
    c.x[i] = static_cast<float>(mid[0]);
    c.y[i] = static_cast<float>(mid[1]);
    c.z[i] = static_cast<float>(mid[2]);
    c.spread_cos[i] = static_cast<float>(least);
    c.spread_sin[i] = static_cast<float>(std::sqrt(1 - least * least));
  }
  return c;
}

}  // namespace

uint32_t relight_way(const float way[3]) {
  const float unit = 1 / (std::fabs(way[0]) + std::fabs(way[1]) + std::fabs(way[2]));
  float a = way[0] * unit, b = way[1] * unit;
  if (way[2] < 0) {
    const float folded = std::copysign(1 - std::fabs(b), a);
    b = std::copysign(1 - std::fabs(a), b);
    a = folded;
  }
  constexpr float half = 0.5f * kRelightWaySide;
  const auto cell = [](float at) {
    return std::min(static_cast<uint32_t>((at + 1) * half), kRelightWaySide - 1);
  };
  return cell(b) * kRelightWaySide + cell(a);
}

void mark_relight_ways(std::span<uint32_t, kRelightWays> cells, const double axis[3],
                       double tangent, uint32_t bit) {
  static const Cells of = make_cells();
  const double cosine = 1 / std::sqrt(1 + tangent * tangent);
  const auto c = static_cast<float>(cosine), s = static_cast<float>(tangent * cosine);
  const auto x = static_cast<float>(axis[0]), y = static_cast<float>(axis[1]),
             z = static_cast<float>(axis[2]);
  // Nearer the axis than the cone's half angle and the cell's own spread together.
  for (uint32_t i = 0; i < kRelightWays; i++) {
    const bool near =
        of.x[i] * x + of.y[i] * y + of.z[i] * z >= of.spread_cos[i] * c - of.spread_sin[i] * s;
    cells[i] |= near ? bit : 0u;
  }
}

}  // namespace ge::render
