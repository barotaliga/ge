// Meshlets (meshlets.hpp): the greedy local cut and each meshlet's sphere and normal cone.
//
// ge:summary Meshlets: the greedy local cut of a triangle list and each meshlet's bounds
// ge:keywords render meshlets build_meshlets normal-cone bounding-sphere cluster-culling
// ge:skill render
// ge:test tests/render_meshlets_test.cpp
#include "render/meshlets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ge::render {

namespace {

struct V3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(V3 a, V3 b) { return (a.x * b.x) + (a.y * b.y) + (a.z * b.z); }
V3 cross(V3 a, V3 b) {
  return {(a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x)};
}

// The sphere round the meshlet's vertices and the cone round its triangles' normals.
void bound(Meshlet& m, const Meshlets& out, std::span<const float> positions) {
  const auto at = [&](uint32_t local) {
    const size_t v = out.vertices[m.vertex_offset + local];
    return V3{positions[v * 3], positions[(v * 3) + 1], positions[(v * 3) + 2]};
  };
  V3 lo = at(0);
  V3 hi = lo;
  for (uint32_t i = 1; i < m.vertex_count; ++i) {
    const V3 p = at(i);
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  const V3 c{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
  float r2 = 0.0f;
  for (uint32_t i = 0; i < m.vertex_count; ++i) {
    const V3 d = sub(at(i), c);
    r2 = std::max(r2, dot(d, d));
  }
  m.center[0] = c.x;
  m.center[1] = c.y;
  m.center[2] = c.z;
  m.radius = std::sqrt(r2);

  // The triangles' unit normals, their mean the cone's axis.
  std::vector<V3> normals;
  std::vector<V3> corners;
  V3 sum{};
  for (uint32_t t = 0; t < m.triangle_count; ++t) {
    const size_t base = m.triangle_offset + (size_t{t} * 3);
    const V3 a = at(out.triangles[base]);
    const V3 n = cross(sub(at(out.triangles[base + 1]), a), sub(at(out.triangles[base + 2]), a));
    const float len = std::sqrt(dot(n, n));
    if (len <= 1e-12f) continue;  // degenerate: no facing to keep
    const V3 u{n.x / len, n.y / len, n.z / len};
    normals.push_back(u);
    corners.push_back(a);
    sum = {sum.x + u.x, sum.y + u.y, sum.z + u.z};
  }
  m.cone_apex[0] = c.x;
  m.cone_apex[1] = c.y;
  m.cone_apex[2] = c.z;
  m.cone_cutoff = 1.0f;
  const float slen = std::sqrt(dot(sum, sum));
  if (normals.empty() || slen <= 1e-6f) return;
  const V3 axis{sum.x / slen, sum.y / slen, sum.z / slen};
  m.cone_axis[0] = axis.x;
  m.cone_axis[1] = axis.y;
  m.cone_axis[2] = axis.z;
  float min_dot = 1.0f;
  for (const V3& n : normals) min_dot = std::min(min_dot, dot(n, axis));
  if (min_dot <= 0.1f) return;  // the normals spread past ~84 degrees: never culled whole
  // The apex: back along the axis far enough that every triangle's plane is in front of it.
  float max_t = 0.0f;
  for (size_t i = 0; i < normals.size(); ++i) {
    const float t = dot(sub(c, corners[i]), normals[i]) / dot(axis, normals[i]);
    max_t = std::max(max_t, t);
  }
  m.cone_apex[0] = c.x - (axis.x * max_t);
  m.cone_apex[1] = c.y - (axis.y * max_t);
  m.cone_apex[2] = c.z - (axis.z * max_t);
  m.cone_cutoff = std::sqrt(1.0f - (min_dot * min_dot));
}

}  // namespace

Meshlets build_meshlets(std::span<const float> positions, std::span<const uint32_t> indices,
                        uint32_t max_vertices, uint32_t max_triangles) {
  max_vertices = std::clamp<uint32_t>(max_vertices, 3, 255);
  max_triangles = std::clamp<uint32_t>(max_triangles, 1, 255);
  Meshlets out;
  const auto tri_count = static_cast<uint32_t>(indices.size() / 3);
  const auto vert_count = static_cast<uint32_t>(positions.size() / 3);
  if (tri_count == 0) return out;

  // Each vertex's triangles (compressed rows).
  std::vector<uint32_t> first(size_t{vert_count} + 1, 0);
  for (uint32_t i = 0; i < tri_count * 3; ++i) ++first[indices[i] + 1];
  for (uint32_t v = 0; v < vert_count; ++v) first[v + 1] += first[v];
  std::vector<uint32_t> fill(first.begin(), first.end() - 1);
  std::vector<uint32_t> adjacent(size_t{tri_count} * 3);
  for (uint32_t i = 0; i < tri_count * 3; ++i) adjacent[fill[indices[i]]++] = i / 3;

  std::vector<uint8_t> taken(tri_count, 0);
  std::vector<uint32_t> local(vert_count, 0);  // a vertex's local index + 1 in the open meshlet
  std::vector<uint32_t> candidates;
  Meshlet open;
  uint32_t next_free = 0;
  V3 sum{};  // the open meshlet's vertices summed, for its centroid

  // A triangle's distance squared from the open meshlet's centroid.
  const auto distance2 = [&](uint32_t t) {
    const float inv = 1.0f / static_cast<float>(std::max<uint32_t>(open.vertex_count, 1));
    const V3 c{sum.x * inv, sum.y * inv, sum.z * inv};
    V3 m{};
    for (uint32_t k = 0; k < 3; ++k) {
      const size_t v = indices[(t * 3) + k];
      m = {m.x + positions[v * 3], m.y + positions[(v * 3) + 1], m.z + positions[(v * 3) + 2]};
    }
    const V3 d = sub(V3{m.x / 3.0f, m.y / 3.0f, m.z / 3.0f}, c);
    return dot(d, d);
  };

  const auto new_vertices = [&](uint32_t t) {
    uint32_t n = 0;
    for (uint32_t k = 0; k < 3; ++k) n += local[indices[(t * 3) + k]] == 0 ? 1 : 0;
    return n;
  };
  const auto fits = [&](uint32_t t) {
    return open.triangle_count < max_triangles &&
           open.vertex_count + new_vertices(t) <= max_vertices;
  };
  const auto add = [&](uint32_t t) {
    taken[t] = 1;
    for (uint32_t k = 0; k < 3; ++k) {
      const uint32_t v = indices[(t * 3) + k];
      if (local[v] == 0) {
        out.vertices.push_back(v);
        local[v] = ++open.vertex_count;
        sum = {sum.x + positions[size_t{v} * 3], sum.y + positions[(size_t{v} * 3) + 1],
               sum.z + positions[(size_t{v} * 3) + 2]};
        for (uint32_t a = first[v]; a < first[v + 1]; ++a) {
          if (taken[adjacent[a]] == 0) candidates.push_back(adjacent[a]);
        }
      }
      out.triangles.push_back(static_cast<uint8_t>(local[v] - 1));
    }
    ++open.triangle_count;
  };
  const auto close = [&] {
    for (uint32_t i = 0; i < open.vertex_count; ++i)
      local[out.vertices[open.vertex_offset + i]] = 0;
    bound(open, out, positions);
    out.meshlets.push_back(open);
    open = Meshlet{};
    open.vertex_offset = static_cast<uint32_t>(out.vertices.size());
    open.triangle_offset = static_cast<uint32_t>(out.triangles.size());
    candidates.clear();
    sum = V3{};
  };

  for (;;) {
    // The best neighbour: fewest new vertices, then nearest the centroid, then the lowest index.
    uint32_t best = tri_count;
    uint32_t best_new = 4;
    float best_d2 = 0.0f;
    size_t keep = 0;
    for (const uint32_t c : candidates) {
      if (taken[c] != 0) continue;
      candidates[keep++] = c;
      if (!fits(c)) continue;
      const uint32_t n = new_vertices(c);
      if (n > best_new) continue;
      const float d2 = distance2(c);
      if (n < best_new || d2 < best_d2 || (d2 == best_d2 && c < best)) {
        best = c;
        best_new = n;
        best_d2 = d2;
      }
    }
    candidates.resize(keep);
    if (best == tri_count) {  // no neighbour fits: the next free triangle in index order
      while (next_free < tri_count && taken[next_free] != 0) ++next_free;
      if (next_free == tri_count) break;
      if (open.triangle_count > 0 && !fits(next_free)) {
        close();
        continue;
      }
      best = next_free;
    }
    add(best);
  }
  if (open.triangle_count > 0) close();
  return out;
}

bool meshlet_backfacing(const Meshlet& m, const float eye[3]) {
  if (m.cone_cutoff >= 1.0f) return false;
  const V3 d{m.cone_apex[0] - eye[0], m.cone_apex[1] - eye[1], m.cone_apex[2] - eye[2]};
  const float len = std::sqrt(dot(d, d));
  if (len <= 0.0f) return false;
  const V3 axis{m.cone_axis[0], m.cone_axis[1], m.cone_axis[2]};
  return dot(d, axis) >= m.cone_cutoff * len;
}

}  // namespace ge::render
