// THE WOUNDS ON A QUAKE III ARENA FIGURE: where a round drew blood (the scene's blood, `owner`
// the one struck), pinned to the triangle of that figure's skin nearest the spot (`q3_wound_pin`:
// which of its meshes, which triangle, where on it), and found again each frame on the skin as it
// stands (`q3_wound_place`), so the hole and the blood round it ride the body: walking, falling
// through its death, or lying limp (v_ragdoll) wherever the blow threw it.
//
// A pin keeps its mesh's index count: a figure drawn at another level of detail has other
// triangles, and the wound is not shown until it is drawn at its own again.
//
// ge:summary Quake III's wounds on a figure: a hit pinned to its skin and found as it stands
// ge:keywords q3 q3-wounds wound pin skin bullet-hole blood-stain limp ragdoll q3_wound_pin
// ge:keywords q3_wound_place
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <cmath>
#include <cstdint>
#include <span>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"

namespace shooters_edge::client {

// Where on a figure's skin a wound is: mesh `mesh` of the figure's own (counted from its first),
// triangle `tri`, at `a` along its second corner and `b` along its third from the first.
struct Q3WoundPin {
  uint32_t mesh = 0, index_count = 0, tri = 0;
  float a = 0, b = 0;
};

namespace q3_wound_detail {

// Corner `c` of triangle `tri` of `m`, in the map (its place applied).
inline void corner(const ge::brush::app::PlacedMesh& m, uint32_t tri, int c, float out[3]) {
  const float* p = m.vertices[m.indices[size_t(tri) * 3 + size_t(c)]].pos;
  for (int k = 0; k < 3; ++k)
    out[k] = m.place.origin[k] + p[0] * m.place.axis[0][k] + p[1] * m.place.axis[1][k] +
             p[2] * m.place.axis[2][k];
}

inline float dot(const float u[3], const float v[3]) {
  return u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
}

// The point of triangle (p0, p1, p2) nearest `q`, as (a, b): p0 + a (p1 - p0) + b (p2 - p0).
inline void nearest(const float p0[3], const float p1[3], const float p2[3], const float q[3],
                    float& a, float& b) {
  const float e1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
  const float e2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
  const float d[3] = {q[0] - p0[0], q[1] - p0[1], q[2] - p0[2]};
  const float aa = dot(e1, e1), ab = dot(e1, e2), bb = dot(e2, e2);
  const float da = dot(d, e1), db = dot(d, e2);
  const float det = aa * bb - ab * ab;
  a = b = 0;
  if (!(det > 1e-12f)) return;
  a = (bb * da - ab * db) / det;
  b = (aa * db - ab * da) / det;
  if (a >= 0 && b >= 0 && a + b <= 1) return;
  // Outside: the nearest of the three edges.
  const auto on_edge = [](float t) { return t < 0 ? 0.0f : t > 1 ? 1.0f : t; };
  float best = 1e30f;
  const float cand[3][2] = {
      {on_edge(aa > 0 ? da / aa : 0), 0}, {0, on_edge(bb > 0 ? db / bb : 0)}, {0, 0}};
  float third[2] = {0, 0};
  {
    // The edge p1 -> p2: p0 + (1 - t) e1 + t e2.
    const float f[3] = {e2[0] - e1[0], e2[1] - e1[1], e2[2] - e1[2]};
    const float g[3] = {d[0] - e1[0], d[1] - e1[1], d[2] - e1[2]};
    const float ff = dot(f, f);
    const float t = on_edge(ff > 0 ? dot(g, f) / ff : 0);
    third[0] = 1 - t;
    third[1] = t;
  }
  const float all[3][2] = {
      {cand[0][0], cand[0][1]}, {cand[1][0], cand[1][1]}, {third[0], third[1]}};
  for (const auto& c : all) {
    float off2 = 0;
    for (int k = 0; k < 3; ++k) {
      const float o = p0[k] + c[0] * e1[k] + c[1] * e2[k] - q[k];
      off2 += o * o;
    }
    if (off2 < best) best = off2, a = c[0], b = c[1];
  }
}

}  // namespace q3_wound_detail

// The figure's skin (its meshes, as placed this frame) nearest `at` (map units): true and
// `out` set when it has a triangle within `reach` units of it.
inline bool q3_wound_pin(std::span<const ge::brush::app::PlacedMesh> figure, const float at[3],
                         float reach, Q3WoundPin* out) {
  namespace d = q3_wound_detail;
  float best = reach * reach;
  bool found = false;
  for (uint32_t m = 0; m < figure.size(); ++m) {
    const ge::brush::app::PlacedMesh& mesh = figure[m];
    const auto tris = uint32_t(mesh.indices.size() / 3);
    for (uint32_t t = 0; t < tris; ++t) {
      bool inside = true;
      for (int c = 0; c < 3; ++c)
        inside &= mesh.indices[size_t(t) * 3 + size_t(c)] < mesh.vertices.size();
      if (!inside) continue;
      float p[3][3];
      for (int c = 0; c < 3; ++c) d::corner(mesh, t, c, p[c]);
      float a = 0, b = 0;
      d::nearest(p[0], p[1], p[2], at, a, b);
      float off2 = 0;
      for (int k = 0; k < 3; ++k) {
        const float o = p[0][k] + a * (p[1][k] - p[0][k]) + b * (p[2][k] - p[0][k]) - at[k];
        off2 += o * o;
      }
      if (off2 < best) {
        best = off2;
        found = true;
        *out = {m, uint32_t(mesh.indices.size()), t, a, b};
      }
    }
  }
  return found;
}

// Where pin `pin` is on the figure's skin as it stands now (map units), and the skin's outward
// facing there (unit): false when its mesh is gone or drawn at another level of detail.
inline bool q3_wound_place(std::span<const ge::brush::app::PlacedMesh> figure,
                           const Q3WoundPin& pin, float at[3], float facing[3]) {
  namespace d = q3_wound_detail;
  if (pin.mesh >= figure.size()) return false;
  const ge::brush::app::PlacedMesh& mesh = figure[pin.mesh];
  if (mesh.indices.size() != pin.index_count || size_t(pin.tri) * 3 + 2 >= mesh.indices.size())
    return false;
  for (int c = 0; c < 3; ++c)
    if (mesh.indices[size_t(pin.tri) * 3 + size_t(c)] >= mesh.vertices.size()) return false;
  float p[3][3];
  for (int c = 0; c < 3; ++c) d::corner(mesh, pin.tri, c, p[c]);
  const float e1[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
  const float e2[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
  // Counter-clockwise seen from outside (PlacedMesh): e1 x e2 points out.
  float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                e1[0] * e2[1] - e1[1] * e2[0]};
  const float len = std::sqrt(d::dot(n, n));
  if (!(len > 1e-9f)) return false;
  for (int k = 0; k < 3; ++k) {
    at[k] = p[0][k] + pin.a * e1[k] + pin.b * e2[k];
    facing[k] = n[k] / len;
  }
  return true;
}

}  // namespace shooters_edge::client
