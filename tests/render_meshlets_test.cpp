// engine/render/meshlets.hpp: a grid of shared vertices and a faceted ellipsoid cut into meshlets
// within the limits, every triangle in exactly one meshlet with its winding kept, the same cut each
// time; every vertex inside its meshlet's sphere; the cone culls a flat patch seen from behind and
// never a meshlet with a triangle that faces the viewer.
//
// ge:summary Tests for meshlets: the cut's limits and coverage, spheres, the normal cone
// ge:keywords test render meshlets build_meshlets meshlet_backfacing normal-cone
// ge:skill render testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "render/mesh.hpp"
#include "render/meshlets.hpp"

namespace {

namespace r = ge::render;

// A flat grid in the x/z plane at y = 0, `n` by `n` quads sharing their vertices, facing +y.
void grid(int n, std::vector<float>* pos, std::vector<uint32_t>* idx) {
  for (int z = 0; z <= n; ++z) {
    for (int x = 0; x <= n; ++x) {
      pos->insert(pos->end(), {static_cast<float>(x), 0.0f, static_cast<float>(z)});
    }
  }
  const auto at = [&](int x, int z) { return static_cast<uint32_t>((z * (n + 1)) + x); };
  for (int z = 0; z < n; ++z) {
    for (int x = 0; x < n; ++x) {
      // (b - a) x (c - a) points +y for a, (x, z+1), (x+1, z).
      idx->insert(idx->end(), {at(x, z), at(x, z + 1), at(x + 1, z)});
      idx->insert(idx->end(), {at(x + 1, z), at(x, z + 1), at(x + 1, z + 1)});
    }
  }
}

// A triangle as its three vertex indices turned so the smallest leads (winding kept).
std::array<uint32_t, 3> canon(uint32_t a, uint32_t b, uint32_t c) {
  if (b < a && b < c) return {b, c, a};
  if (c < a && c < b) return {c, a, b};
  return {a, b, c};
}

// Every meshlet within its limits, every triangle once, every vertex inside its sphere.
void check_cut(const r::Meshlets& ms, const std::vector<float>& pos,
               const std::vector<uint32_t>& idx) {
  std::vector<std::array<uint32_t, 3>> want;
  for (size_t t = 0; t + 2 < idx.size(); t += 3)
    want.push_back(canon(idx[t], idx[t + 1], idx[t + 2]));
  std::vector<std::array<uint32_t, 3>> got;
  for (const r::Meshlet& m : ms.meshlets) {
    CHECK(m.vertex_count >= 1 && m.vertex_count <= r::kMeshletMaxVertices);
    CHECK(m.triangle_count >= 1 && m.triangle_count <= r::kMeshletMaxTriangles);
    for (uint32_t t = 0; t < m.triangle_count; ++t) {
      uint32_t v[3];
      for (uint32_t k = 0; k < 3; ++k) {
        const uint8_t l = ms.triangles[m.triangle_offset + (t * 3) + k];
        CHECK(l < m.vertex_count);
        v[k] = ms.vertices[m.vertex_offset + l];
      }
      got.push_back(canon(v[0], v[1], v[2]));
    }
    for (uint32_t i = 0; i < m.vertex_count; ++i) {
      const size_t v = ms.vertices[m.vertex_offset + i];
      float d2 = 0.0f;
      for (size_t a = 0; a < 3; ++a) d2 += std::pow(pos[(v * 3) + a] - m.center[a], 2.0f);
      CHECK(std::sqrt(d2) <= m.radius + 1e-4f);
    }
  }
  std::sort(want.begin(), want.end());
  std::sort(got.begin(), got.end());
  CHECK(got == want);
}

}  // namespace

TEST(a_grid_cuts_into_full_compact_meshlets_and_the_same_way_twice) {
  std::vector<float> pos;
  std::vector<uint32_t> idx;
  grid(32, &pos, &idx);
  const r::Meshlets ms = r::build_meshlets(pos, idx);
  check_cut(ms, pos, idx);
  // 2048 triangles in 124-triangle meshlets: the cut stays near full (22 today).
  CHECK(ms.meshlets.size() <= 26);
  const r::Meshlets again = r::build_meshlets(pos, idx);
  CHECK(again.vertices == ms.vertices && again.triangles == ms.triangles);
  // A compact patch: no meshlet spans more than a quarter of the grid.
  for (const r::Meshlet& m : ms.meshlets) CHECK(m.radius < 11.0f);
}

TEST(small_limits_and_a_faceted_mesh_are_cut_within_them) {
  r::MeshData e;
  const float c[3] = {0.0f, 1.0f, 0.0f};
  const float radii[3] = {1.0f, 2.0f, 1.5f};
  r::add_ellipsoid(e, c, radii, 12, 16, 0);
  const r::Meshlets ms = r::build_meshlets(e.positions, e.indices);
  check_cut(ms, e.positions, e.indices);
  std::vector<float> pos;
  std::vector<uint32_t> idx;
  grid(9, &pos, &idx);
  const r::Meshlets small = r::build_meshlets(pos, idx, 16, 10);
  for (const r::Meshlet& m : small.meshlets) CHECK(m.vertex_count <= 16 && m.triangle_count <= 10);
  CHECK(r::build_meshlets(pos, std::vector<uint32_t>{}).meshlets.empty());
}

TEST(the_cone_culls_a_patch_seen_from_behind_and_never_a_visible_triangle) {
  std::vector<float> pos;
  std::vector<uint32_t> idx;
  grid(16, &pos, &idx);
  const r::Meshlets flat = r::build_meshlets(pos, idx);
  const float below[3] = {8.0f, -5.0f, 8.0f};
  const float above[3] = {8.0f, 5.0f, 8.0f};
  for (const r::Meshlet& m : flat.meshlets) {
    CHECK(m.cone_cutoff < 0.01f);
    CHECK(r::meshlet_backfacing(m, below));
    CHECK(!r::meshlet_backfacing(m, above));
  }
  // An ellipsoid seen from many places: a meshlet called back-facing has no triangle facing the
  // eye.
  r::MeshData e;
  const float c[3] = {0.0f, 0.0f, 0.0f};
  const float radii[3] = {1.0f, 1.0f, 1.0f};
  r::add_ellipsoid(e, c, radii, 16, 24, 0);
  const r::Meshlets ms = r::build_meshlets(e.positions, e.indices, 64, 24);
  int culled = 0;
  for (int k = 0; k < 8; ++k) {
    const float a = static_cast<float>(k) * 0.785f;
    const float eye[3] = {4.0f * std::cos(a), 1.0f, 4.0f * std::sin(a)};
    for (const r::Meshlet& m : ms.meshlets) {
      if (!r::meshlet_backfacing(m, eye)) continue;
      ++culled;
      for (uint32_t t = 0; t < m.triangle_count; ++t) {
        float p[3][3];
        for (uint32_t j = 0; j < 3; ++j) {
          const size_t v =
              ms.vertices[m.vertex_offset + ms.triangles[m.triangle_offset + (t * 3) + j]];
          for (size_t q = 0; q < 3; ++q) p[j][q] = e.positions[(v * 3) + q];
        }
        const float u[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
        const float w[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        const float n[3] = {(u[1] * w[2]) - (u[2] * w[1]), (u[2] * w[0]) - (u[0] * w[2]),
                            (u[0] * w[1]) - (u[1] * w[0])};
        const float to_eye[3] = {eye[0] - p[0][0], eye[1] - p[0][1], eye[2] - p[0][2]};
        CHECK((n[0] * to_eye[0]) + (n[1] * to_eye[1]) + (n[2] * to_eye[2]) <= 1e-5f);
      }
    }
  }
  CHECK(culled > 0);  // the far side of the ball is skipped whole somewhere
}
