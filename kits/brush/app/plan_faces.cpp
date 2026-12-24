// The plan's grid: a face goes into every square its box touches (and a hair more, for the rounding
// of the test), counted first and then laid out, so each square lists its faces in the scene's
// order.
//
// ge:summary Definitions for the scene's faces by the plan's squares and the ray straight up
// ge:keywords plan_faces first_over plan-grid ray-up barycentric
// ge:skill brush
// ge:test tests/brush_plan_faces_test.cpp
#include "brush/app/plan_faces.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ge::brush::app {

namespace {

constexpr double kHair = 0.01;      // m round a face's box
constexpr int kMostSquares = 512;   // a side
constexpr double kLeastCell = 0.5;  // m

struct Box {
  double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
};

Box box_of(const Scene& s, size_t t) {
  Box b;
  for (size_t k = 0; k < 3; ++k) {
    const DrawVertex& v = s.vertices[s.indices[t + k]];
    for (size_t a = 0; a < 2; ++a) {
      b.lo[a] = std::min(b.lo[a], double(v.pos[a * 2]) - kHair);
      b.hi[a] = std::max(b.hi[a], double(v.pos[a * 2]) + kHair);
    }
  }
  return b;
}

bool stands(const Scene& s, size_t t) {
  const uint32_t kind = uint32_t(s.vertices[s.indices[t]].kind);
  return kind == uint32_t(kSolid) || kind == uint32_t(kSky);
}

int square(double v, double from, double cell, int n) {
  return std::clamp(int(std::floor((v - from) / cell)), 0, n - 1);
}

}  // namespace

PlanFaces plan_faces(const Scene& s) {
  PlanFaces g;
  g.scene = &s;
  Box all;
  size_t count = 0;
  for (size_t t = 0; t + 2 < s.indices.size(); t += 3) {
    if (!stands(s, t)) continue;
    const Box b = box_of(s, t);
    for (int a = 0; a < 2; ++a) {
      all.lo[a] = std::min(all.lo[a], b.lo[a]);
      all.hi[a] = std::max(all.hi[a], b.hi[a]);
    }
    ++count;
  }
  if (count == 0) return g;
  // About a face a square, by the map's own shape.
  const double wide = all.hi[0] - all.lo[0], deep = all.hi[1] - all.lo[1];
  g.cell = std::max({std::sqrt(wide * deep / double(count)), wide / kMostSquares,
                     deep / kMostSquares, kLeastCell});
  g.x0 = all.lo[0], g.z0 = all.lo[1];
  g.nx = std::clamp(int(std::ceil(wide / g.cell)), 1, kMostSquares);
  g.nz = std::clamp(int(std::ceil(deep / g.cell)), 1, kMostSquares);
  g.at.assign(size_t(g.nx) * size_t(g.nz) + 1, 0);
  const auto each = [&](const auto& put) {
    for (size_t t = 0; t + 2 < s.indices.size(); t += 3) {
      if (!stands(s, t)) continue;
      const Box b = box_of(s, t);
      const int i1 = square(b.hi[0], g.x0, g.cell, g.nx), j1 = square(b.hi[1], g.z0, g.cell, g.nz);
      for (int j = square(b.lo[1], g.z0, g.cell, g.nz); j <= j1; ++j)
        for (int i = square(b.lo[0], g.x0, g.cell, g.nx); i <= i1; ++i)
          put(size_t(j) * size_t(g.nx) + size_t(i), uint32_t(t));
    }
  };
  each([&](size_t c, uint32_t) { ++g.at[c + 1]; });
  for (size_t c = 1; c < g.at.size(); ++c) g.at[c] += g.at[c - 1];
  g.faces.resize(g.at.back());
  std::vector<uint32_t> next(g.at.begin(), g.at.end() - 1);
  each([&](size_t c, uint32_t t) { g.faces[next[c]++] = t; });
  return g;
}

Over first_over(const PlanFaces& g, double x, double z, double y0) {
  Over out;
  if (g.nx == 0) return out;
  const Scene& s = *g.scene;
  const size_t c =
      size_t(square(z, g.z0, g.cell, g.nz)) * size_t(g.nx) + size_t(square(x, g.x0, g.cell, g.nx));
  for (uint32_t k = g.at[c]; k < g.at[c + 1]; ++k) {
    const size_t t = g.faces[k];
    const DrawVertex& a = s.vertices[s.indices[t]];
    const DrawVertex& b = s.vertices[s.indices[t + 1]];
    const DrawVertex& d = s.vertices[s.indices[t + 2]];
    // The point in the triangle's plan (x, z) by its barycentric weights.
    const double area = (b.pos[2] - d.pos[2]) * (a.pos[0] - d.pos[0]) +
                        (d.pos[0] - b.pos[0]) * (a.pos[2] - d.pos[2]);
    if (std::fabs(area) < 1e-12) continue;
    const double wa =
        ((b.pos[2] - d.pos[2]) * (x - d.pos[0]) + (d.pos[0] - b.pos[0]) * (z - d.pos[2])) / area;
    const double wb =
        ((d.pos[2] - a.pos[2]) * (x - d.pos[0]) + (a.pos[0] - d.pos[0]) * (z - d.pos[2])) / area;
    const double wc = 1 - wa - wb;
    if (wa < 0 || wb < 0 || wc < 0) continue;
    const double y = wa * a.pos[1] + wb * b.pos[1] + wc * d.pos[1];
    if (y > y0 && y < out.y) {
      out.y = y;
      out.kind = int(a.kind);
    }
  }
  return out;
}

}  // namespace ge::brush::app
