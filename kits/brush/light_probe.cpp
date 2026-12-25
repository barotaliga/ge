// The baked light under a point (light_probe.hpp).
//
// ge:summary The baked light on the floor under a point, off the map's lightmaps
// ge:keywords light-probe light_below make_light_probe light_point
// ge:skill brush
#include "brush/light_probe.hpp"

#include <algorithm>
#include <cmath>

namespace ge::brush {

namespace {

constexpr float kUpward = 0.1f;  // a face's normal z at least this to count as a floor

// The triangle at `first` (into Map::indices) as three positions.
void corners(const Map& map, uint32_t first, const float* c[3]) {
  for (int k = 0; k < 3; ++k) c[k] = map.vertices[map.indices[first + k]].pos;
}

bool upward(const float* c[3]) {
  const float ax = c[1][0] - c[0][0], ay = c[1][1] - c[0][1], az = c[1][2] - c[0][2];
  const float bx = c[2][0] - c[0][0], by = c[2][1] - c[0][1], bz = c[2][2] - c[0][2];
  const float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
  const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
  return len > 0 && std::fabs(nz) / len >= kUpward;
}

// The cell of a coordinate, clamped to the grid.
int cell_of(float v, float lo, int n) {
  return std::clamp(static_cast<int>(std::floor((v - lo) / kProbeCell)), 0, n - 1);
}

// One luxel's channel `c` (0..1), clamped to the lightmap.
float luxel(const Map& map, const Lightmap& lm, int x, int y, int c) {
  x = std::clamp(x, 0, static_cast<int>(lm.width) - 1);
  y = std::clamp(y, 0, static_cast<int>(lm.height) - 1);
  const size_t at = lm.offset + (static_cast<size_t>(y) * lm.width + static_cast<size_t>(x)) * 3;
  return at + 2 < map.light_rgb.size() ? map.light_rgb[at + static_cast<size_t>(c)] / 255.0f : 0;
}

// Whether the triangle at `first` is a floor lit by its vertices: colours stored, and not white
// at all three corners, which is how a map's compiler writes a face it never lit.
bool vertex_lit(const Map& map, uint32_t first) {
  if (map.vertex_rgba.size() < map.vertices.size() * 4) return false;
  for (int k = 0; k < 3; ++k) {
    const uint8_t* rgba = &map.vertex_rgba[static_cast<size_t>(map.indices[first + k]) * 4];
    if (std::min({rgba[0], rgba[1], rgba[2]}) < 255) return true;
  }
  return false;
}

// A surface's lightmap coordinates (`lm`) at `p`, a point on its plane but not always inside it:
// `lm` is affine on the plane, so the corners of its largest triangle give it anywhere (a
// polygon's first corners can lie on one line). False when every triangle is degenerate.
bool lm_on_plane(const Map& map, const Surface& s, const double p[3], double lm[2]) {
  double best = 0;
  uint32_t pick = 0;
  int u = 0, v = 1;
  for (uint32_t t = s.first; t + 2 < s.first + s.count && t + 2 < map.indices.size(); t += 3) {
    const float* a = map.vertices[map.indices[t]].pos;
    const float* b = map.vertices[map.indices[t + 1]].pos;
    const float* c = map.vertices[map.indices[t + 2]].pos;
    double e1[3], e2[3];
    for (int k = 0; k < 3; ++k) e1[k] = double(b[k]) - a[k], e2[k] = double(c[k]) - a[k];
    const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                         e1[0] * e2[1] - e1[1] * e2[0]};
    // Solved in the two axes the plane is least edge-on to.
    int drop = 0;
    for (int k = 1; k < 3; ++k)
      if (std::abs(n[k]) > std::abs(n[drop])) drop = k;
    if (std::abs(n[drop]) > best) {
      best = std::abs(n[drop]);
      pick = t;
      u = drop == 0 ? 1 : 0;
      v = drop == 2 ? 1 : 2;
    }
  }
  if (best < 1e-9) return false;
  const Vertex& a = map.vertices[map.indices[pick]];
  const Vertex& b = map.vertices[map.indices[pick + 1]];
  const Vertex& c = map.vertices[map.indices[pick + 2]];
  const double e1u = double(b.pos[u]) - a.pos[u], e1v = double(b.pos[v]) - a.pos[v];
  const double e2u = double(c.pos[u]) - a.pos[u], e2v = double(c.pos[v]) - a.pos[v];
  const double det = e1u * e2v - e1v * e2u;
  const double pu = p[u] - a.pos[u], pv = p[v] - a.pos[v];
  const double w1 = (pu * e2v - pv * e2u) / det, w2 = (e1u * pv - e1v * pu) / det;
  for (int k = 0; k < 2; ++k)
    lm[k] = a.lm[k] + w1 * (double(b.lm[k]) - a.lm[k]) + w2 * (double(c.lm[k]) - a.lm[k]);
  return true;
}

// The walk of `light_point` from `node` along start..end: 1 a face answered (`rgb` set), 0 the
// line met nothing under this node, -1 the walk gave up (a tree deeper than any checked map).
int point_walk(const Map& map, int32_t node, const double start[3], const double end[3],
               float rgb[3], int depth) {
  if (node < 0 || size_t(node) >= map.nodes.size()) return 0;  // a leaf: nothing met here
  if (depth > 1024) return -1;
  const Node& n = map.nodes[size_t(node)];
  const Plane& pl = map.planes[n.plane];
  const double front = pl.n[0] * start[0] + pl.n[1] * start[1] + pl.n[2] * start[2] - pl.d;
  const double back = pl.n[0] * end[0] + pl.n[1] * end[1] + pl.n[2] * end[2] - pl.d;
  const int side = front < 0;
  if ((back < 0) == bool(side)) return point_walk(map, n.child[side], start, end, rgb, depth + 1);
  const double frac = front / (front - back);
  double mid[3];
  for (int k = 0; k < 3; ++k) mid[k] = start[k] + (end[k] - start[k]) * frac;
  if (pl.type < 3) mid[pl.type] = pl.d;  // on an axial plane, exactly on it
  const int near = point_walk(map, n.child[side], start, mid, rgb, depth + 1);
  if (near != 0) return near;
  if (size_t(node) < map.node_surfaces.size()) {
    const Map::NodeSurfaces& faces = map.node_surfaces[size_t(node)];
    for (uint32_t i = faces.first; i < faces.first + faces.count && i < map.surfaces.size(); ++i) {
      const Surface& s = map.surfaces[i];
      if (s.kind == SurfaceKind::sky || s.kind == SurfaceKind::liquid) continue;
      if (s.lightmap < 0) continue;  // no lightmap, so no extents to hold the crossing
      const Lightmap& lm = map.lightmaps[size_t(s.lightmap)];
      double uv[2];
      if (!lm_on_plane(map, s, mid, uv)) continue;
      // Texels from the lightmap's first corner (its first luxel's centre is half a luxel in), in
      // whole texels; inside the extents only, the last luxel's 16 texels not counted.
      const auto texels = [](double l, uint32_t luxels) {
        return int64_t(std::floor(16 * (l * luxels - 0.5)));
      };
      const int64_t ds = texels(uv[0], lm.width), dt = texels(uv[1], lm.height);
      if (ds < 0 || dt < 0) continue;
      if (ds > (int64_t(lm.width) - 1) * 16 || dt > (int64_t(lm.height) - 1) * 16) continue;
      for (int c = 0; c < 3; ++c) rgb[c] = luxel(map, lm, int(ds >> 4), int(dt >> 4), c);
      return 1;
    }
  }
  return point_walk(map, n.child[1 - side], mid, end, rgb, depth + 1);
}

}  // namespace

bool light_point(const Map& map, const float p[3], float rgb[3]) {
  rgb[0] = rgb[1] = rgb[2] = 0;
  if (map.models.empty() || map.node_surfaces.size() != map.nodes.size()) return false;
  const double start[3] = {p[0], p[1], p[2]}, end[3] = {p[0], p[1], double(p[2]) - 2048};
  return point_walk(map, map.models[0].head_node, start, end, rgb, 0) == 1;
}

LightProbe make_light_probe(const Map& map) {
  LightProbe p;
  if (map.models.empty() || (map.lightmaps.empty() && map.vertex_rgba.empty())) return p;
  const Model& world = map.models[0];
  std::vector<uint32_t> firsts;
  std::vector<int32_t> maps;
  float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
  for (uint32_t s = world.first_surface; s < world.first_surface + world.surface_count; ++s) {
    if (s >= map.surfaces.size()) break;
    const Surface& sf = map.surfaces[s];
    if (sf.kind == SurfaceKind::sky || sf.kind == SurfaceKind::liquid) continue;
    if (const float a = sf.alpha; a >= 0 && a < 1) continue;  // a window
    // A flame, a flare or a grate in the air is no floor, though its vertices are lit.
    if (sf.lightmap < 0 && sf.texture < map.textures.size() && map.textures[sf.texture].clear)
      continue;
    for (uint32_t i = sf.first; i + 2 < sf.first + sf.count; i += 3) {
      const float* c[3];
      corners(map, i, c);
      if (!upward(c)) continue;
      if (sf.lightmap < 0 && !vertex_lit(map, i)) continue;
      firsts.push_back(i);
      maps.push_back(sf.lightmap);
      for (int k = 0; k < 3; ++k)
        for (int a = 0; a < 2; ++a) {
          lo[a] = std::min(lo[a], c[k][a]);
          hi[a] = std::max(hi[a], c[k][a]);
        }
    }
  }
  if (firsts.empty()) return p;
  p.lo[0] = lo[0];
  p.lo[1] = lo[1];
  p.nx = std::max(1, static_cast<int>(std::ceil((hi[0] - lo[0]) / kProbeCell)));
  p.ny = std::max(1, static_cast<int>(std::ceil((hi[1] - lo[1]) / kProbeCell)));
  const size_t cells = static_cast<size_t>(p.nx) * static_cast<size_t>(p.ny);
  // Two passes: count a cell's triangles, then place them.
  std::vector<uint32_t> count(cells + 1, 0);
  const auto each_cell = [&](uint32_t first, auto&& fn) {
    const float* c[3];
    corners(map, first, c);
    const int x0 = cell_of(std::min({c[0][0], c[1][0], c[2][0]}), p.lo[0], p.nx);
    const int x1 = cell_of(std::max({c[0][0], c[1][0], c[2][0]}), p.lo[0], p.nx);
    const int y0 = cell_of(std::min({c[0][1], c[1][1], c[2][1]}), p.lo[1], p.ny);
    const int y1 = cell_of(std::max({c[0][1], c[1][1], c[2][1]}), p.lo[1], p.ny);
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x) fn(static_cast<size_t>(y) * static_cast<size_t>(p.nx) + x);
  };
  for (uint32_t f : firsts) each_cell(f, [&](size_t k) { ++count[k + 1]; });
  for (size_t k = 0; k < cells; ++k) count[k + 1] += count[k];
  p.start = count;
  p.tris.resize(count[cells]);
  p.lightmap.resize(count[cells]);
  for (size_t t = 0; t < firsts.size(); ++t)
    each_cell(firsts[t], [&](size_t k) {
      p.tris[count[k]] = firsts[t];
      p.lightmap[count[k]] = maps[t];
      ++count[k];
    });
  return p;
}

bool light_below(const LightProbe& probe, const Map& map, const float p[3], float rgb[3],
                 float reach) {
  if (probe.nx == 0 || probe.ny == 0) return false;
  const float gx = (p[0] - probe.lo[0]) / kProbeCell, gy = (p[1] - probe.lo[1]) / kProbeCell;
  if (gx < 0 || gy < 0 || gx >= static_cast<float>(probe.nx) || gy >= static_cast<float>(probe.ny))
    return false;
  const size_t k = static_cast<size_t>(static_cast<int>(gy)) * static_cast<size_t>(probe.nx) +
                   static_cast<size_t>(static_cast<int>(gx));
  float best_z = p[2] - reach;
  bool found = false;
  float uv[2] = {0, 0}, weight[3] = {0, 0, 0};
  int32_t best_map = -1;
  uint32_t best_first = 0;
  for (uint32_t e = probe.start[k]; e < probe.start[k + 1]; ++e) {
    const uint32_t first = probe.tris[e];
    const float* c[3];
    corners(map, first, c);
    // The point's barycentric weights in the triangle seen from above.
    const float d =
        (c[1][1] - c[2][1]) * (c[0][0] - c[2][0]) + (c[2][0] - c[1][0]) * (c[0][1] - c[2][1]);
    if (std::fabs(d) < 1e-6f) continue;
    const float w0 =
        ((c[1][1] - c[2][1]) * (p[0] - c[2][0]) + (c[2][0] - c[1][0]) * (p[1] - c[2][1])) / d;
    const float w1 =
        ((c[2][1] - c[0][1]) * (p[0] - c[2][0]) + (c[0][0] - c[2][0]) * (p[1] - c[2][1])) / d;
    const float w2 = 1 - w0 - w1;
    constexpr float kEdge = -1e-4f;
    if (w0 < kEdge || w1 < kEdge || w2 < kEdge) continue;
    const float z = w0 * c[0][2] + w1 * c[1][2] + w2 * c[2][2];
    if (z > p[2] + 1 || z <= best_z) continue;
    best_z = z;
    found = true;
    best_map = probe.lightmap[e];
    best_first = first;
    weight[0] = w0;
    weight[1] = w1;
    weight[2] = w2;
    const float* l[3];
    for (int i = 0; i < 3; ++i) l[i] = map.vertices[map.indices[first + i]].lm;
    uv[0] = w0 * l[0][0] + w1 * l[1][0] + w2 * l[2][0];
    uv[1] = w0 * l[0][1] + w1 * l[1][1] + w2 * l[2][1];
  }
  if (!found) return false;
  if (best_map >= 0) return lightmap_at(map, best_map, uv, rgb);
  for (int ch = 0; ch < 3; ++ch) {
    rgb[ch] = 0;
    for (int i = 0; i < 3; ++i) {
      const size_t v = map.indices[best_first + static_cast<uint32_t>(i)];
      rgb[ch] += weight[i] * map.vertex_rgba[v * 4 + static_cast<size_t>(ch)] / 255.0f;
    }
    rgb[ch] = std::clamp(rgb[ch], 0.0f, 1.0f);
  }
  return true;
}

bool lightmap_at(const Map& map, int32_t lightmap, const float uv[2], float rgb[3]) {
  if (lightmap < 0 || static_cast<size_t>(lightmap) >= map.lightmaps.size()) return false;
  // `uv` is (luxel + 0.5) / size across the lightmap: back to luxels, then bilinear.
  const Lightmap& lm = map.lightmaps[static_cast<size_t>(lightmap)];
  const float fx = uv[0] * static_cast<float>(lm.width) - 0.5f;
  const float fy = uv[1] * static_cast<float>(lm.height) - 0.5f;
  const int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
  const float tx = fx - static_cast<float>(x0), ty = fy - static_cast<float>(y0);
  for (int ch = 0; ch < 3; ++ch) {
    const float a = luxel(map, lm, x0, y0, ch) * (1 - tx) + luxel(map, lm, x0 + 1, y0, ch) * tx;
    const float b =
        luxel(map, lm, x0, y0 + 1, ch) * (1 - tx) + luxel(map, lm, x0 + 1, y0 + 1, ch) * tx;
    rgb[ch] = a * (1 - ty) + b * ty;
  }
  return true;
}

LightGrid floor_light_grid(const LightProbe& probe, const Map& map) {
  LightGrid grid;
  if (map.models.empty() || probe.tris.empty()) return grid;
  const Model& world = map.models[0];
  for (int k = 0; k < 3; ++k) {
    grid.origin[k] = std::ceil(world.mins[k] / grid.cell[k]) * grid.cell[k];
    const float last = std::floor(world.maxs[k] / grid.cell[k]) * grid.cell[k];
    grid.count[k] = std::max(1, static_cast<int32_t>((last - grid.origin[k]) / grid.cell[k]) + 1);
  }
  // A floor's byte of 128 draws its texture as painted, a grid's of 64: half of it, in two halves.
  constexpr float kShare = 0.25f;
  constexpr size_t kPointBytes = 8;  // the light all round, the one-sided light, its way's angles
  const auto nx = static_cast<size_t>(grid.count[0]), ny = static_cast<size_t>(grid.count[1]);
  grid.points.assign(nx * ny * static_cast<size_t>(grid.count[2]) * kPointBytes, 0);
  uint8_t* point = grid.points.data();
  for (int z = 0; z < grid.count[2]; ++z)
    for (int y = 0; y < grid.count[1]; ++y)
      for (int x = 0; x < grid.count[0]; ++x, point += kPointBytes) {
        const float at[3] = {grid.origin[0] + static_cast<float>(x) * grid.cell[0],
                             grid.origin[1] + static_cast<float>(y) * grid.cell[1],
                             grid.origin[2] + static_cast<float>(z) * grid.cell[2]};
        const uint32_t leaf = leaf_at(map, at);
        if (leaf >= map.leaves.size() || map.leaves[leaf].solid) continue;
        float rgb[3];
        if (!light_below(probe, map, at, rgb)) continue;
        for (int k = 0; k < 3; ++k) {
          // Never none: a point that stores no light at all reads as one in a wall.
          const float lit = std::clamp(rgb[k] * 255.0f * kShare, 1.0f, 255.0f);
          point[k] = point[k + 3] = static_cast<uint8_t>(std::lround(lit));
        }
      }
  return grid;
}

}  // namespace ge::brush
