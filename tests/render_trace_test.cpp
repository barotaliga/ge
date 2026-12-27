// engine/render/trace.hpp: the packed tree keeps the bake's nodes and triangles; on a device, the
// GPU's walk (`trace.wgsl` through `probe_trace`) answers every ray of a scattered scene as the
// CPU tracer does (the same nearest distance, the same blocked or clear), a capsule body is met
// where its surface is, an empty world misses every ray, and the traced ambient occlusion reads
// a corner closed and an open floor open.
//
// ge:summary Tests for rays on the GPU: packing, GPU against CPU hits, capsules, the empty world
// ge:keywords test render ray-tracing bvh trace_any trace_nearest capsule probe_trace
// ge:skill render testing
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "bake/scene.hpp"
#include "bake/trace.hpp"
#include "check.hpp"
#include "core/prng.hpp"
#include "gpu_support.hpp"
#include "render/trace.hpp"

namespace {

namespace r = ge::render;

// A box's twelve triangles, wound outward.
void add_box(std::vector<float>& pos, std::vector<uint32_t>& idx, const float lo[3],
             const float hi[3]) {
  const auto base = static_cast<uint32_t>(pos.size() / 3);
  for (int c = 0; c < 8; ++c) {
    pos.push_back((c & 1) ? hi[0] : lo[0]);
    pos.push_back((c & 2) ? hi[1] : lo[1]);
    pos.push_back((c & 4) ? hi[2] : lo[2]);
  }
  const uint32_t q[6][4] = {{0, 2, 6, 4}, {1, 5, 7, 3}, {0, 4, 5, 1},
                            {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 6, 7, 5}};
  for (const auto& f : q) {
    for (uint32_t k : {f[0], f[1], f[2], f[0], f[2], f[3]}) idx.push_back(base + k);
  }
}

// Forty boxes scattered in a 40 m cube, from one seed.
ge::bake::Scene scattered() {
  ge::bake::Scene s;
  ge::core::Rng rng = ge::core::make_rng(38);
  for (int i = 0; i < 40; ++i) {
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) {
      lo[k] = static_cast<float>(ge::core::next(rng) * 36.0 - 20.0);
      hi[k] = lo[k] + static_cast<float>(0.2 + ge::core::next(rng) * 4.0);
    }
    add_box(s.positions, s.indices, lo, hi);
  }
  return s;
}

std::vector<r::TraceProbeRay> rays_through(int count) {
  std::vector<r::TraceProbeRay> rays(count);
  ge::core::Rng rng = ge::core::make_rng(7);
  for (auto& ray : rays) {
    for (int k = 0; k < 3; ++k) ray.o[k] = static_cast<float>(ge::core::next(rng) * 50.0 - 25.0);
    // Towards a point among the boxes, so most rays meet one.
    for (int k = 0; k < 3; ++k)
      ray.d[k] = static_cast<float>(ge::core::next(rng) * 36.0 - 18.0) - ray.o[k];
    ray.t_max = static_cast<float>(0.2 + ge::core::next(rng) * 1.5);  // in the direction's lengths
  }
  return rays;
}

ge::bake::Ray cpu_ray(const r::TraceProbeRay& p) {
  ge::bake::Ray ray;
  for (int k = 0; k < 3; ++k) ray.o[k] = p.o[k], ray.d[k] = p.d[k];
  ray.t_min = p.t_min;
  ray.t_max = p.t_max;
  return ray;
}

}  // namespace

TEST(the_packed_tree_keeps_the_bakes_nodes_and_triangles) {
  const ge::bake::Scene s = scattered();
  const ge::bake::Bvh bvh = ge::bake::build_bvh(s);
  const r::TracePack p = r::pack_trace(bvh);
  CHECK(p.node_count == bvh.nodes.size() && p.tri_count == bvh.tris.size());
  CHECK(p.nodes.size() == bvh.nodes.size() * 8 && p.tris.size() == bvh.tris.size() * 12);
  CHECK(p.nodes[0] == bvh.nodes[0].lo[0] && p.nodes[6] == bvh.nodes[0].hi[2]);
  CHECK(p.tris[4] == bvh.prim[3] && p.tris[9] == bvh.prim[7]);
  const r::TracePack none = r::build_trace({}, {});
  CHECK(none.node_count == 1 && none.tri_count == 0);
}

TEST(the_gpu_walk_answers_every_ray_as_the_cpu_tracer_does) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const ge::bake::Scene s = scattered();
  const ge::bake::Bvh bvh = ge::bake::build_bvh(s);
  r::TraceScene scene;
  r::create_trace_scene(d, scene, r::pack_trace(bvh));
  const auto rays = rays_through(2000);
  const auto nearest = r::probe_trace(d, scene, rays, false);
  const auto any = r::probe_trace(d, scene, rays, true);
  int hits = 0, wrong_t = 0, wrong_hit = 0, wrong_any = 0;
  for (size_t i = 0; i < rays.size(); ++i) {
    const ge::bake::Ray ray = cpu_ray(rays[i]);
    const ge::bake::Hit h = ge::bake::closest_hit(bvh, ray);
    const bool blocked = ge::bake::occluded(bvh, ray);
    if (h.hit() != nearest[i].hit()) ++wrong_hit;
    if (h.hit() && nearest[i].hit()) {
      ++hits;
      if (std::fabs(h.t - nearest[i].t) > 1e-3f * std::max(1.0f, h.t)) ++wrong_t;
    }
    if (blocked != any[i].hit()) ++wrong_any;
  }
  CHECK(hits > 150 && hits < 1900);
  CHECK(wrong_hit == 0 && wrong_t == 0 && wrong_any == 0);
  CHECK(d.errors.load() == 0);
}

// Every other box a cage: both walks look the same place of the same picture up.
TEST(the_gpu_walk_goes_through_the_same_holes) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::bake::Scene s = scattered();
  ge::core::Rng rng = ge::core::make_rng(11);
  for (size_t v = 0; v < s.positions.size() / 3 * 2; ++v)
    s.uvs.push_back(static_cast<float>(ge::core::next(rng) * 6.0 - 3.0));
  for (const uint32_t size : {7u, 16u}) {  // one whose rows start inside a number
    ge::bake::Holes h{size, size + 2, {}, 0.5f};
    for (uint32_t t = 0; t < size * (size + 2); ++t)
      h.stops.push_back(ge::core::next(rng) < 0.5 ? 1 : 0);
    s.holes.push_back(h);
  }
  for (size_t t = 0; t < s.triangles(); ++t) {
    const size_t box = t / 12;
    s.tri_holes.push_back(box % 2 == 0 ? ge::bake::kNoHoles : static_cast<uint32_t>(box / 2 % 2));
  }
  const ge::bake::Bvh bvh = ge::bake::build_bvh(s);
  const ge::bake::Bvh solid = ge::bake::build_bvh(scattered());
  r::TraceScene scene;
  r::create_trace_scene(d, scene, r::pack_trace(bvh));
  const auto rays = rays_through(2000);
  const auto nearest = r::probe_trace(d, scene, rays, false);
  const auto any = r::probe_trace(d, scene, rays, true);
  int through = 0, wrong = 0;
  for (size_t i = 0; i < rays.size(); ++i) {
    const ge::bake::Ray ray = cpu_ray(rays[i]);
    const ge::bake::Hit h = ge::bake::closest_hit(bvh, ray);
    const ge::bake::Hit was = ge::bake::closest_hit(solid, ray);
    through += was.hit() && (!h.hit() || h.t > was.t) ? 1 : 0;
    const bool same = h.hit() == nearest[i].hit() && h.hit() == any[i].hit() &&
                      (!h.hit() || std::fabs(h.t - nearest[i].t) <= 1e-3f * std::max(1.0f, h.t));
    wrong += same ? 0 : 1;
  }
  CHECK_MSG(through > 40, "through " + std::to_string(through));
  CHECK(wrong <= 2);  // a ray through a texel's very edge may fall either side
  CHECK(d.errors.load() == 0);
}

// A ray made of a surface that isn't there passes every box test: left to walk, one such pixel
// visits the whole tree and holds the frame for a third of a second.
TEST(a_ray_that_is_no_number_visits_nothing) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  r::TraceScene scene;
  r::create_trace_scene(d, scene, r::pack_trace(ge::bake::build_bvh(scattered())));
  constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
  constexpr float kEndless = std::numeric_limits<float>::infinity();
  std::vector<r::TraceProbeRay> rays(6);
  for (float& x : rays[1].d) x = kNone;
  rays[2].d[0] = kNone;
  rays[3].d[1] = -kEndless;
  for (float& x : rays[4].o) x = kNone;
  rays[5].o[2] = kEndless;
  for (const bool any : {false, true}) {
    const auto hits = r::probe_trace(d, scene, rays, any);
    CHECK(hits[0].visits > 0);
    for (size_t i = 1; i < rays.size(); i++) CHECK(!hits[i].hit() && hits[i].visits == 0);
  }
  CHECK(d.errors.load() == 0);
}

TEST(a_capsule_body_is_met_at_its_surface_and_an_empty_world_misses) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  r::TraceScene scene;
  r::create_trace_scene(d, scene, r::build_trace({}, {}));
  const r::TraceBody body{{0, 0, 10}, {0, 2, 10}, 0.5f};
  r::TraceProbeRay side, top, miss;
  side.o[1] = 1;  // towards the cylinder's side, 9.5 m away
  top.o[1] = 10, top.o[2] = 10, top.d[2] = 0, top.d[1] = -1;  // down onto the upper sphere: 7.5 m
  miss.o[0] = 3;                                              // past it
  const std::vector<r::TraceProbeRay> rays = {side, top, miss};
  auto before = r::probe_trace(d, scene, rays, false);
  for (const auto& h : before) CHECK(!h.hit());
  r::set_trace_bodies(d, scene, std::span(&body, 1));
  auto after = r::probe_trace(d, scene, rays, false);
  CHECK(after[0].hit() && after[0].body && std::fabs(after[0].t - 9.5f) < 1e-3f);
  CHECK(std::fabs(after[0].normal[2] + 1.0f) < 1e-3f);
  CHECK(after[1].hit() && std::fabs(after[1].t - 7.5f) < 1e-3f);
  CHECK(!after[2].hit());
  auto any = r::probe_trace(d, scene, rays, true);
  CHECK(any[0].hit() && any[1].hit() && !any[2].hit());
  CHECK(d.errors.load() == 0);
}
