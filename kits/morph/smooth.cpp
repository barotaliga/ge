// A morph model's smooth normals: each frame's vertex normals from its triangles.
//
// ge:summary A morph frame's smooth vertex normals, summed over a position's seam copies
// ge:keywords smooth normals area-weighted seam frame morph
// ge:skill morph
// ge:test tests/morph_smooth_test.cpp
#include "morph/smooth.hpp"

#include <algorithm>
#include <cmath>

namespace ge::morph {

namespace {

struct V {
  double x = 0, y = 0, z = 0;
};
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V unit(V a) {
  const double l = std::sqrt(dot(a, a));
  return l > 0 ? a * (1.0 / l) : a;
}

V at(const std::vector<float>& p, size_t i) { return {p[i * 3], p[i * 3 + 1], p[i * 3 + 2]}; }

}  // namespace

std::vector<float> frame_normals(const Model& m, const Frame& f) {
  const size_t n = m.vertex_count();
  int most = 0;
  for (int s : m.source_vertex) most = std::max(most, s);
  std::vector<V> by_source(size_t(most) + 1);
  for (size_t t = 0; t + 2 < m.indices.size(); t += 3) {
    const V a = at(f.positions, m.indices[t]), b = at(f.positions, m.indices[t + 1]),
            c = at(f.positions, m.indices[t + 2]);
    const V face = cross(b - a, c - a);  // area-weighted
    for (int k = 0; k < 3; k++) {
      V& s = by_source[size_t(m.source_vertex[m.indices[t + size_t(k)]])];
      s = s + face;
    }
  }
  std::vector<float> out(n * 3);
  for (size_t i = 0; i < n; i++) {
    const V u = unit(by_source[size_t(m.source_vertex[i])]);
    out[i * 3] = float(u.x);
    out[i * 3 + 1] = float(u.y);
    out[i * 3 + 2] = float(u.z);
  }
  return out;
}

}  // namespace ge::morph
