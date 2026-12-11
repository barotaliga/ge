// The map and the figures as r_raytrace's rays see them (world_rays.hpp).
//
// ge:summary The map's faces as the rays' tree, the casters' boxes as capsules, the scene set
// ge:keywords raytrace r_raytrace world-trace trace-bodies capsule
// ge:skill brush render
// ge:test tests/brush_world_rays_test.cpp
#include "brush/app/world_rays.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "brush/app/bsp_draw.hpp"

namespace ge::brush::app {

void world_triangles(const Map& map, std::vector<float>& positions,
                     std::vector<uint32_t>& indices) {
  positions.clear();
  indices.clear();
  if (map.models.empty()) return;
  const Model& world = map.models[0];
  // Each corner once, in the order the faces first reach it.
  std::vector<uint32_t> slot(map.vertices.size(), UINT32_MAX);
  const uint32_t end =
      std::min<uint32_t>(world.first_surface + world.surface_count, uint32_t(map.surfaces.size()));
  for (uint32_t s = world.first_surface; s < end; ++s) {
    const Surface& f = map.surfaces[s];
    if (f.kind == SurfaceKind::sky || f.kind == SurfaceKind::liquid) continue;
    if (f.texture < map.textures.size()) {
      const Texture& t = map.textures[f.texture];
      if (t.sky || t.liquid != Liquid::none) continue;
    }
    const uint32_t last = std::min<uint32_t>(f.first + f.count, uint32_t(map.indices.size()));
    for (uint32_t i = f.first; i + 3 <= last; i += 3) {
      uint32_t corner[3];
      bool whole = true;
      for (uint32_t k = 0; k < 3 && whole; ++k) {
        const uint32_t v = map.indices[i + k];
        if (v >= map.vertices.size()) {
          whole = false;
          break;
        }
        if (slot[v] == UINT32_MAX) {
          double e[3];
          to_engine(map.vertices[v].pos, e);
          slot[v] = uint32_t(positions.size() / 3);
          positions.insert(positions.end(), {float(e[0]), float(e[1]), float(e[2])});
        }
        corner[k] = slot[v];
      }
      if (!whole) continue;
      // Wound so the triangle's normal (e1 x e2) is the face's: the side it is seen from.
      const Vertex& v0 = map.vertices[map.indices[i]];
      float tip[3];
      for (int k = 0; k < 3; ++k) tip[k] = v0.pos[k] + v0.nrm[k];
      double a[3], b[3];
      to_engine(v0.pos, a);
      to_engine(tip, b);
      const float* p0 = &positions[size_t{corner[0]} * 3];
      const float* p1 = &positions[size_t{corner[1]} * 3];
      const float* p2 = &positions[size_t{corner[2]} * 3];
      const double e1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
      const double e2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
      const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                           e1[0] * e2[1] - e1[1] * e2[0]};
      const double facing = n[0] * (b[0] - a[0]) + n[1] * (b[1] - a[1]) + n[2] * (b[2] - a[2]);
      if (facing < 0) std::swap(corner[1], corner[2]);
      indices.insert(indices.end(), {corner[0], corner[1], corner[2]});
    }
  }
}

render::TracePack world_trace(const Map& map) {
  std::vector<float> positions;
  std::vector<uint32_t> indices;
  world_triangles(map, positions, indices);
  return render::build_trace(positions, indices);
}

std::vector<render::TraceBody> caster_bodies(std::span<const CasterBox> boxes) {
  std::vector<render::TraceBody> out;
  for (const CasterBox& b : boxes) {
    if (b.lamp) continue;
    if (out.size() >= render::kTraceBodies) break;
    float size[3], mid[3];
    int axis = 0;
    for (int k = 0; k < 3; ++k) {
      size[k] = std::max(b.hi[k] - b.lo[k], 0.0f);
      mid[k] = 0.5f * (b.lo[k] + b.hi[k]);
      if (size[k] > size[axis]) axis = k;
    }
    const float thin = std::min(size[(axis + 1) % 3], size[(axis + 2) % 3]);
    if (thin <= 0) continue;
    render::TraceBody body;
    body.radius = 0.5f * thin;
    const float half = std::max(0.5f * size[axis] - body.radius, 0.0f);
    for (int k = 0; k < 3; ++k) body.a[k] = body.b[k] = mid[k];
    body.a[axis] -= half;
    body.b[axis] += half;
    out.push_back(body);
  }
  return out;
}

int ray_bodies(std::span<const CasterBox> boxes, float (*rows)[4]) {
  const std::vector<render::TraceBody> bodies = caster_bodies(boxes);
  const size_t kept = std::min(bodies.size(), size_t{kRayBodies});
  // Two rows a capsule: its first end with the radius, then its second end.
  std::span<float[4]> out(rows, kept * 2);
  for (size_t i = 0; i < kept; ++i) {
    const render::TraceBody& cap = bodies[i];
    std::copy_n(cap.a, 3, out[2 * i]);
    std::copy_n(cap.b, 3, out[(2 * i) + 1]);
    out[2 * i][3] = cap.radius;
    out[(2 * i) + 1][3] = 0;
  }
  return int(kept);
}

void set_bsp_trace(gpu::Device& device, BspDraw& draw, const render::TracePack& pack) {
  render::create_trace_scene(device, draw.trace, pack);
}

}  // namespace ge::brush::app
