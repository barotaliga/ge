// kits/brush/app/world_rays.hpp: the world model's faces become the rays' triangles in metres in
// the engine's frame (y up), the sky and the liquids and the brush models left out, each corner
// once, each triangle wound to its face's normal; the casters' boxes become capsules along their
// longest side, lamps none; a moving light's rays strike the floor and give its bounce points.
//
// ge:summary Tests for r_raytrace's world: the map's faces and the casters' capsules
// ge:keywords test brush raytrace r_raytrace world-trace trace-bodies capsule
// ge:skill brush testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/world_rays.hpp"
#include "check.hpp"

namespace {

namespace b = ge::brush;
namespace ba = ge::brush::app;

void add_quad(b::Map& m, float z, uint32_t texture, b::SurfaceKind kind) {
  const uint32_t base = uint32_t(m.vertices.size());
  const float corners[4][2] = {{0, 0}, {40, 0}, {40, 40}, {0, 40}};
  for (const auto& c : corners) {
    b::Vertex v;
    v.pos[0] = c[0];
    v.pos[1] = c[1];
    v.pos[2] = z;
    v.nrm[2] = 1;  // the face looks up
    m.vertices.push_back(v);
  }
  b::Surface s;
  s.texture = texture;
  s.kind = kind;
  s.first = uint32_t(m.indices.size());
  for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(base + i);
  s.count = 6;
  m.surfaces.push_back(s);
}

// A floor, a sky face, a water face in the world model; a door's face in model 1.
b::Map sample_map() {
  b::Map m;
  m.textures.resize(3);
  m.textures[1].sky = true;
  m.textures[2].liquid = b::Liquid::water;
  add_quad(m, 0, 0, b::SurfaceKind::planar);
  add_quad(m, 200, 1, b::SurfaceKind::planar);
  add_quad(m, -40, 2, b::SurfaceKind::planar);
  add_quad(m, 80, 0, b::SurfaceKind::planar);
  m.models.resize(2);
  m.models[0].first_surface = 0;
  m.models[0].surface_count = 3;
  m.models[1].first_surface = 3;
  m.models[1].surface_count = 1;
  return m;
}

TEST(world_keeps_the_solid_faces) {
  std::vector<float> positions;
  std::vector<uint32_t> indices;
  ba::world_triangles(sample_map(), positions, indices);
  CHECK(indices.size() == 6);             // the floor's two triangles alone
  CHECK(positions.size() == size_t{12});  // its four corners, each once
  for (uint32_t i : indices) CHECK(i < 4);
  // The far corner (40, 40, 0) units: 1 m along x, height 0, 1 m along the map's y.
  bool far = false;
  for (size_t v = 0; v < positions.size(); v += 3) {
    CHECK(std::fabs(positions[v + 1]) < 1e-6);  // the floor lies at height 0 (y up)
    if (std::fabs(std::fabs(positions[v]) - 1) < 1e-6 &&
        std::fabs(std::fabs(positions[v + 2]) - 1) < 1e-6)
      far = true;
  }
  CHECK(far);
  // Each triangle wound to its face's normal: the floor's look up (+y in the engine's frame).
  for (size_t t = 0; t < indices.size(); t += 3) {
    const float* a = &positions[size_t{indices[t]} * 3];
    const float* b = &positions[size_t{indices[t + 1]} * 3];
    const float* c = &positions[size_t{indices[t + 2]} * 3];
    const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    CHECK(e1[2] * e2[0] - e1[0] * e2[2] > 0);
  }
  const ge::render::TracePack pack = ba::world_trace(sample_map());
  CHECK(pack.tri_count == 2);
  CHECK(pack.node_count >= 1);
}

TEST(a_face_that_lets_light_through_is_left_out) {
  // A flame's or a beam's face (46's translucent contents) is drawn, but casts no shadow.
  b::Map m;
  m.textures.resize(2);
  m.textures[1].clear = true;
  add_quad(m, 0, 0, b::SurfaceKind::planar);
  add_quad(m, 120, 1, b::SurfaceKind::planar);
  m.models.resize(1);
  m.models[0].surface_count = 2;
  std::vector<float> positions;
  std::vector<uint32_t> indices;
  ba::world_triangles(m, positions, indices);
  CHECK(indices.size() == 6);  // the floor's two triangles alone
  for (size_t v = 1; v < positions.size(); v += 3) CHECK(std::fabs(positions[v]) < 1e-6);
}

TEST(empty_map_is_an_empty_world) {
  const ge::render::TracePack pack = ba::world_trace(b::Map{});
  CHECK(pack.tri_count == 0);
  CHECK(pack.node_count >= 1);
}

TEST(boxes_become_capsules) {
  std::vector<ba::CasterBox> boxes(3);
  boxes[0] = {{-0.3f, 0, -0.3f}, {0.3f, 1.8f, 0.3f}};  // standing
  boxes[1] = {{0, 0, 0}, {1.6f, 0.4f, 0.5f}};          // lying along x
  boxes[2] = {{0, 0, 0}, {0.2f, 0.2f, 0.2f}};
  boxes[2].lamp = true;
  const auto bodies = ba::caster_bodies(boxes);
  CHECK(bodies.size() == 2);
  CHECK(std::fabs(bodies[0].radius - 0.3f) < 1e-6);
  CHECK(std::fabs(bodies[0].a[1] - 0.3f) < 1e-6);
  CHECK(std::fabs(bodies[0].b[1] - 1.5f) < 1e-6);
  CHECK(bodies[0].a[0] == 0 && bodies[0].b[0] == 0);
  CHECK(std::fabs(bodies[1].radius - 0.2f) < 1e-6);
  CHECK(std::fabs(bodies[1].a[0] - 0.2f) < 1e-6);
  CHECK(std::fabs(bodies[1].b[0] - 1.4f) < 1e-6);
  CHECK(std::fabs(bodies[1].a[1] - 0.2f) < 1e-6);
  // As the world's pass reads them: two rows a capsule, the radius in the first's w.
  float rows[ba::kRayBodies * 2][4] = {};
  CHECK(ba::ray_bodies(boxes, nullptr, rows) == 2);
  CHECK(rows[0][3] == bodies[0].radius && rows[1][1] == bodies[0].b[1]);
  CHECK(rows[2][0] == bodies[1].a[0] && rows[3][3] == 0);
  std::vector<ba::CasterBox> many(ge::render::kTraceBodies + 5, boxes[0]);
  CHECK(ba::caster_bodies(many).size() == ge::render::kTraceBodies);
  CHECK(ba::ray_bodies(many, nullptr, rows) == ba::kRayBodies);
  // Past kRayBodies the nearest to the eye are kept: the far ones first in the list, the near one
  // (the player's own figure, listed last) still meets the rays.
  std::vector<ba::CasterBox> crowd(ba::kRayBodies + 4, boxes[0]);
  for (ba::CasterBox& b : crowd) b.lo[0] += 40, b.hi[0] += 40;
  crowd.push_back(boxes[0]);
  const double eye[3] = {0, 1.6, 0};
  CHECK(ba::ray_bodies(crowd, eye, rows) == ba::kRayBodies);
  CHECK(rows[0][0] == bodies[0].a[0] && rows[0][3] == bodies[0].radius);
}

TEST(moving_light_bounces_off_the_floor) {
  const ge::render::TracePack pack = ba::world_trace(sample_map());
  const ge::bake::Bvh world = ba::world_bvh(pack);
  CHECK(world.tris.size() == 2);
  // The light a little over the floor's middle (the floor's corners give its middle).
  std::vector<float> positions;
  std::vector<uint32_t> indices;
  ba::world_triangles(sample_map(), positions, indices);
  float mid[3] = {0, 0, 0};
  for (size_t v = 0; v < positions.size(); v += 3)
    for (int k = 0; k < 3; ++k) mid[k] += positions[v + k] / 4;
  ba::DynamicLight light;
  light.pos[0] = mid[0], light.pos[1] = 0.25, light.pos[2] = mid[2];
  light.radius = 8;
  float rows[ba::kBouncePoints * 3][4] = {};
  const int n = ba::bounce_points(world, {&light, 1}, 1.0, rows);
  CHECK(n > 0 && n < ba::kBouncePoints);  // the rays downward strike it, the rest go free
  for (ptrdiff_t i = 0; i < ptrdiff_t{n}; ++i) {
    CHECK(std::fabs(rows[i * 3][1] - 0.05f) < 1e-3);    // a hair over the floor
    CHECK(rows[i * 3][3] > 0);                          // a share of the light
    CHECK(std::fabs(rows[(i * 3) + 1][1] - 1) < 1e-5);  // the floor's normal, up to the light
    CHECK(rows[(i * 3) + 2][0] > 0);
  }
  // A light of its wall's (a share of the lightmap) bounces nothing.
  light.of_wall = true;
  CHECK(ba::bounce_points(world, {&light, 1}, 1.0, rows) == 0);
}

// One wide floor (map units), its texture 0.
b::Map floor_map(float half) {
  b::Map m;
  m.textures.resize(1);
  const uint32_t base = uint32_t(m.vertices.size());
  const float corners[4][2] = {{-half, -half}, {half, -half}, {half, half}, {-half, half}};
  for (const auto& c : corners) {
    b::Vertex v;
    v.pos[0] = c[0];
    v.pos[1] = c[1];
    v.nrm[2] = 1;
    m.vertices.push_back(v);
  }
  b::Surface s;
  s.kind = b::SurfaceKind::planar;
  for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(base + i);
  s.count = 6;
  m.surfaces.push_back(s);
  m.models.resize(1);
  m.models[0].surface_count = 1;
  return m;
}

// world_rays.cpp's (and bsp.wgsl's modern_dynamic_light's) falloff, before the facing.
double falloff(double d, double reach) {
  if (d >= reach) return 0;
  const double x = d / reach, x2 = x * x;
  const double edge = std::clamp(1.0 - x2 * x2, 0.0, 1.0);
  const double at_match = std::max(1.0 - 3.0 / reach, 0.0);
  return at_match * (9.0 + 0.36) / (d * d + 0.36) * edge * edge;
}

TEST(bounce_takes_the_walls_colour) {
  const ge::render::TracePack pack = ba::world_trace(floor_map(400));
  CHECK(ba::world_textures(pack) == std::vector<uint32_t>(pack.tri_count, 0));
  const ge::bake::Bvh world = ba::world_bvh(pack);
  ba::DynamicLight light;
  light.pos[1] = 1.0;
  light.radius = 8;
  const std::vector<std::array<float, 3>> red(pack.tri_count, {0.6f, 0.1f, 0.05f});
  float rows[ba::kBouncePoints * 3][4] = {};
  const int n = ba::bounce_points(world, {&light, 1}, 1.0, rows, red);
  CHECK(n > 0);
  for (ptrdiff_t i = 0; i < ptrdiff_t{n}; ++i) {
    const float* c = rows[(i * 3) + 2];
    CHECK(std::fabs(c[0] / c[1] - 6.0f) < 1e-3f && std::fabs(c[0] / c[2] - 12.0f) < 1e-3f);
  }
}

// THE BOUNCE'S STRENGTH (M104e): the points bounce_points makes, summed as bsp.wgsl's bounce_light
// sums them, light a point over a lit floor as the floor's one bounce does, worked out by many
// rays from the point (each meeting the floor where the light lit it, given back by its albedo).
TEST(bounce_matches_one_bounce_of_the_floor) {
  const ge::render::TracePack pack = ba::world_trace(floor_map(1200));
  const ge::bake::Bvh world = ba::world_bvh(pack);
  constexpr double kAlbedo = 0.2;
  const std::vector<std::array<float, 3>> grey(pack.tri_count, {0.2f, 0.2f, 0.2f});
  ba::DynamicLight light;
  light.pos[1] = 1.0;
  light.radius = 8;
  float rows[ba::kBouncePoints * 3][4] = {};
  const int n = ba::bounce_points(world, {&light, 1}, 1.0, rows, grey);
  CHECK(n > 0);
  // A point 2 m up and 1.5 m aside, looking down at the floor.
  const double p[3] = {1.5, 2.0, 0.0}, nrm[3] = {0, -1, 0};
  double vpl = 0;
  for (ptrdiff_t i = 0; i < ptrdiff_t{n}; ++i) {
    const float* a = rows[i * 3];
    const float* an = rows[(i * 3) + 1];
    const double to[3] = {a[0] - p[0], a[1] - p[1], a[2] - p[2]};
    const double d2 = std::max(to[0] * to[0] + to[1] * to[1] + to[2] * to[2], 0.25);
    const double len = std::sqrt(d2);
    const double cx = std::max(-(an[0] * to[0] + an[1] * to[1] + an[2] * to[2]) / len, 0.0);
    const double cy = std::max((nrm[0] * to[0] + nrm[1] * to[1] + nrm[2] * to[2]) / len, 0.0);
    vpl += rows[(i * 3) + 2][0] * a[3] * cx * cy / d2;
  }
  // The reference: cosine-weighted rays from p down to the floor (y 0), each the floor's light
  // there times its albedo (the irradiance is the mean of rho E under cosine sampling).
  double ref = 0;
  const int kSide = 400;
  for (int u = 0; u < kSide; ++u)
    for (int v = 0; v < kSide; ++v) {
      const double r = std::sqrt((u + 0.5) / kSide), a = 6.283185307179586 * (v + 0.5) / kSide;
      const double dx = r * std::cos(a), dz = r * std::sin(a), dy = -std::sqrt(1 - r * r);
      const double t = p[1] / -dy;
      const double q[3] = {p[0] + dx * t, 0.0, p[2] + dz * t};
      const double l[3] = {light.pos[0] - q[0], light.pos[1] - q[1], light.pos[2] - q[2]};
      const double dl = std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
      ref += kAlbedo * falloff(dl, light.radius) * (l[1] / dl);
    }
  ref /= double(kSide) * kSide;
  CHECK(ref > 0);
  CHECK(std::fabs(vpl / ref - 1.0) < 0.25);
}

}  // namespace
