// The map and the figures as r_raytrace's rays see them (world_rays.hpp).
//
// ge:summary The map's faces as the rays' tree, the casters' boxes as capsules, the scene set
// ge:keywords raytrace r_raytrace world-trace trace-bodies capsule
// ge:skill brush render
// ge:test tests/brush_world_rays_test.cpp
#include "brush/app/world_rays.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

#include "brush/app/bsp_draw.hpp"

namespace ge::brush::app {

void world_triangles(const Map& map, std::vector<float>& positions, std::vector<uint32_t>& indices,
                     std::vector<uint32_t>* textures) {
  positions.clear();
  indices.clear();
  if (textures != nullptr) textures->clear();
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
      if (t.sky || t.liquid != Liquid::none || t.clear) continue;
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
      if (textures != nullptr) textures->push_back(f.texture);
    }
  }
}

render::TracePack world_trace(const Map& map) {
  std::vector<float> positions;
  std::vector<uint32_t> indices;
  std::vector<uint32_t> textures;
  world_triangles(map, positions, indices, &textures);
  if (indices.empty()) return render::build_trace(positions, indices);
  // Built as render::build_trace builds it, so each triangle's texture can ride in its spare float.
  bake::Scene scene;
  scene.positions = std::move(positions);
  scene.indices = std::move(indices);
  const bake::Bvh bvh = bake::build_bvh(scene);
  render::TracePack pack = render::pack_trace(bvh);
  for (uint32_t i = 0; i < pack.tri_count && i < bvh.tris.size(); ++i)
    pack.tris[size_t{i} * 12 + 3] = float(textures[bvh.tris[i]]);
  return pack;
}

std::vector<uint32_t> world_textures(const render::TracePack& pack) {
  std::vector<uint32_t> out(pack.tri_count);
  for (uint32_t i = 0; i < pack.tri_count; ++i) out[i] = uint32_t(pack.tris[size_t{i} * 12 + 3]);
  return out;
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

int ray_bodies(std::span<const CasterBox> boxes, const double eye[3], float (*rows)[4]) {
  // The nearest boxes to the eye first: a map strewn with items (a shard, a box of shells at every
  // turn) has more casters round the eye than the pass takes, and the player's own figure, listed
  // last, must not be the one left out.
  std::vector<CasterBox> near(boxes.begin(), boxes.end());
  if (eye != nullptr && near.size() > size_t{kRayBodies}) {
    const auto gap = [eye](const CasterBox& b) {
      double d2 = 0;
      for (int k = 0; k < 3; ++k) {
        const double out = std::max({double(b.lo[k]) - eye[k], eye[k] - double(b.hi[k]), 0.0});
        d2 += out * out;
      }
      return d2;
    };
    std::stable_sort(near.begin(), near.end(),
                     [&](const CasterBox& a, const CasterBox& b) { return gap(a) < gap(b); });
  }
  const std::vector<render::TraceBody> bodies = caster_bodies(near);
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

bake::Bvh world_bvh(const render::TracePack& pack) {
  bake::Bvh bvh;
  if (pack.tri_count == 0) return bvh;
  bvh.nodes.resize(pack.node_count);
  for (uint32_t i = 0; i < pack.node_count; ++i) {
    const float* o = &pack.nodes[size_t{i} * 8];
    bake::BvhNode& n = bvh.nodes[i];
    for (int k = 0; k < 3; ++k) n.lo[k] = o[k], n.hi[k] = o[4 + k];
    n.first = std::bit_cast<uint32_t>(o[3]);
    n.count = std::bit_cast<uint32_t>(o[7]);
  }
  bvh.tris.resize(pack.tri_count);
  bvh.prim.resize(size_t{pack.tri_count} * 9);
  for (uint32_t i = 0; i < pack.tri_count; ++i) {
    bvh.tris[i] = i;
    for (int v = 0; v < 3; ++v)
      std::memcpy(&bvh.prim[size_t{i} * 9 + size_t{3} * v],
                  &pack.tris[size_t{i} * 12 + size_t{4} * v], 3 * sizeof(float));
  }
  return bvh;
}

namespace {

// How much of the light a wall gives back where its texture's colour is not known (bounce_points'
// `albedo` empty or short).
constexpr double kBounceAlbedo = 0.35;
// bsp.wgsl's modern_dynamic_light: eased within kCoreM of its middle, the classic's at kMatchM.
constexpr double kCoreM = 0.6, kMatchM = 3.0;
// A bounce point stands this far off its wall, toward the light, so its rays leave the wall.
constexpr double kOffWallM = 0.05;

// The modern look's falloff of a light of `reach` at `d`, before the face's facing.
double falloff(double d, double reach) {
  if (d >= reach) return 0;
  const double x = d / reach, x2 = x * x;
  const double edge = std::clamp(1.0 - x2 * x2, 0.0, 1.0);
  const double at_match = std::max(1.0 - kMatchM / reach, 0.0);
  const double core2 = kCoreM * kCoreM;
  return at_match * (kMatchM * kMatchM + core2) / (d * d + core2) * edge * edge;
}

}  // namespace

int bounce_points(const bake::Bvh& world, std::span<const DynamicLight> lights, double strength,
                  float (*rows)[4], std::span<const std::array<float, 3>> albedo) {
  if (world.nodes.empty() || world.prim.empty()) return 0;
  // The two brightest over their reach (a light of its wall's, a share of the lightmap, is none).
  int pick[2] = {-1, -1};
  double best[2] = {0, 0};
  for (size_t i = 0; i < lights.size(); ++i) {
    const DynamicLight& l = lights[i];
    if (l.of_wall || l.radius <= kMatchM) continue;
    const double power = (0.2126 * l.colour[0] + 0.7152 * l.colour[1] + 0.0722 * l.colour[2]) *
                         l.strength(strength) * l.radius;
    if (power > best[0]) {
      best[1] = best[0], pick[1] = pick[0];
      best[0] = power, pick[0] = int(i);
    } else if (power > best[1]) {
      best[1] = power, pick[1] = int(i);
    }
  }
  const int sources = (pick[0] >= 0 ? 1 : 0) + (pick[1] >= 0 ? 1 : 0);
  if (sources == 0) return 0;
  const int each = kBouncePoints / sources;
  int n = 0;
  for (int s = 0; s < sources; ++s) {
    const DynamicLight& l = lights[size_t(pick[s])];
    const double k = l.strength(strength);
    for (int r = 0; r < each; ++r) {
      // A Fibonacci spiral over the sphere, the same every frame, so the points ride the light.
      const double z = 1.0 - (2.0 * (r + 0.5) / each);
      const double ring = std::sqrt(std::max(1.0 - z * z, 0.0));
      const double a = 2.39996322972865332 * r;
      bake::Ray ray{};
      for (int c = 0; c < 3; ++c) ray.o[c] = float(l.pos[c]);
      ray.d[0] = float(ring * std::cos(a));
      ray.d[1] = float(z);
      ray.d[2] = float(ring * std::sin(a));
      ray.t_min = 0.01f;
      ray.t_max = float(l.radius);
      const bake::Hit hit = bake::closest_hit(world, ray);
      if (!hit.hit()) continue;
      const double t = hit.t;
      const double at[3] = {l.pos[0] + ray.d[0] * t, l.pos[1] + ray.d[1] * t,
                            l.pos[2] + ray.d[2] * t};
      const double f = falloff(t, l.radius) * k * l.beam_share(at);
      if (f <= 0) continue;
      const float* e = &world.prim[size_t{hit.tri} * 9];
      double nrm[3] = {(e[4] * e[8]) - (e[5] * e[7]), (e[5] * e[6]) - (e[3] * e[8]),
                       (e[3] * e[7]) - (e[4] * e[6])};
      const double len = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
      if (len <= 0) continue;
      // Toward the light: the side the ray came from.
      const double side = (nrm[0] * ray.d[0] + nrm[1] * ray.d[1] + nrm[2] * ray.d[2]) > 0 ? -1 : 1;
      for (double& c : nrm) c *= side / len;
      // Its share: the patch the ray stands for (4 pi t^2 / rays of the sphere, over pi for a
      // wall that gives light back evenly); the light it gives back, the wall's own colour of it.
      const double share = t * t * 4.0 / each;
      double back[3] = {kBounceAlbedo, kBounceAlbedo, kBounceAlbedo};
      if (hit.tri < albedo.size())
        for (int i = 0; i < 3; ++i) back[i] = albedo[hit.tri][size_t(i)];
      float* p = rows[ptrdiff_t{n} * 3];
      float* q = rows[(ptrdiff_t{n} * 3) + 1];
      float* c = rows[(ptrdiff_t{n} * 3) + 2];
      for (int i = 0; i < 3; ++i) {
        p[i] = float(ray.o[i] + (ray.d[i] * t) + (nrm[i] * kOffWallM));
        q[i] = float(nrm[i]);
        c[i] = float(l.colour[i] * f * back[i]);
      }
      p[3] = float(share), q[3] = 0, c[3] = 0;
      ++n;
    }
  }
  return n;
}

void set_bsp_trace(gpu::Device& device, BspDraw& draw, const render::TracePack& pack) {
  render::create_trace_scene(device, draw.trace, pack);
  draw.ray_world = world_bvh(pack);
  draw.ray_textures = world_textures(pack);
  draw.ray_albedo.clear();
}

}  // namespace ge::brush::app
