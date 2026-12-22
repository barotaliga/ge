// engine/render/water_wakes.hpp: a map's texels over a body's box (all of them where the box
// covers the level, none where it lies off it); every body with rings on screen gets a map of its
// own, up to kWaterWakeMaps, the nearest first and none for a pool behind the camera; two halves
// of a pool given the same rings draw the picture of the pool whole, the seam included; and a
// body someone went into is drawn without the foam's and the rain's code, the picture the same.
//
// ge:summary Tests for the water's wake maps: one a body, laid over its box, seamless in a pool
// ge:keywords test render water wake rings map bake churn crater seam split-pool gpu
// ge:skill render water testing
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/water_wakes.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;

// A pool 2 m deep between `x0` and `x1`, `z0` and `z1`, its level at 1 m.
void add_pool(gw::World& world, double x0, double z0, double x1, double z1) {
  gw::Hull h;
  h.planes = {{0, 1, 0, 1},    {0, -1, 0, 1}, {1, 0, 0, x1},
              {-1, 0, 0, -x0}, {0, 0, 1, z1}, {0, 0, -1, -z0}};
  const std::vector<gw::Hull> hulls{h};
  gw::Body& b = world.bodies[static_cast<size_t>(gw::add_volume(world, hulls))];
  b.level = 1;
  b.box[0] = x0;
  b.box[1] = z0;
  b.box[2] = x1;
  b.box[3] = z1;
}

}  // namespace

TEST(a_wake_map_is_laid_over_its_bodys_box) {
  constexpr uint32_t kSide = r::kWaterWakeTexels;
  const float wide[4] = {-1000, -1000, 1000, 1000};
  const r::WakeTexels all = r::wake_texels(0, 0, 0.02, wide);
  CHECK(all.x == 0 && all.y == 0 && all.cols == kSide && all.rows == kSide);
  const float off[4] = {10, -1, 12, 1};
  CHECK(r::wake_texels(0, 0, 0.02, off).cols == 0);
  // A box from 1 m left of the middle to past the right edge, and 1 m deep either side: two texels
  // to spare each way.
  const float part[4] = {-1, -1, 50, 1};
  const r::WakeTexels some = r::wake_texels(0, 0, 0.32, part);
  CHECK(some.x == 128 - 4 - 2 && some.x + some.cols == kSide);
  CHECK(some.y == 128 - 4 - 2 && some.rows == 8 + 4);
}

TEST(two_halves_of_a_pool_draw_the_rings_of_the_whole) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  constexpr uint32_t kW = 96, kH = 72;
  ge::gpu::PipelineSet pipelines;
  r::FrameTargets targets = r::create_targets(d, "test", kW, kH);
  wgpu::Buffer uniforms =
      r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  wgpu::BindGroupLayout layout = r::frame_layout(d);
  r::Sky sky;
  r::create_sky(d, pipelines, sky, uniforms, layout);
  r::Water water;
  r::create_water(d, pipelines, water, layout);
  r::Post post;
  r::create_post(d, pipelines, post, layout, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(pipelines.finish(d));
  ge::gpu::end_load(d);
  auto frame = r::frame_group(d, layout, uniforms, sky);
  r::create_water_targets(d, water, targets);
  // The pool whole, its two halves, and two pools behind the eye.
  gw::World world(ge::wind::Field{});
  add_pool(world, 248, 250, 264, 266);
  add_pool(world, 248, 250, 256, 266);
  add_pool(world, 256, 250, 264, 266);
  add_pool(world, 248, 200, 264, 216);
  add_pool(world, 248, 180, 264, 196);
  r::WaterDraw draw;
  draw.room = 0.3;
  for (const gw::Body& b : world.bodies) r::add_water_body(d, water, b, draw);
  wgpu::BindGroup pg = r::post_group(d, post, targets.hdr_view);
  r::FrameRecorder rec;
  rec.init(d, "test.timer", 9);
  const ge::gpu::Target out = ge::gpu::create_target(d, "test.final", kW, kH);
  r::FrameView v;
  v.eye[0] = 256.3;
  v.eye[1] = 3;
  v.eye[2] = 251;
  v.pitch = -0.6;
  v.sun_elevation = 0.5;
  v.time_s = 6;
  CHECK(water.p_draw[1] != water.p_draw[2]);
  const auto shot = [&](bool halves, bool full) {
    for (size_t i = 0; i < water.bodies.size(); ++i)
      water.bodies[i].hidden = i < 3 && (i == 0) == halves;
    r::FrameUniforms staged{};
    rec.begin_frame(d);
    r::fill_uniforms(staged, v, kW, kH);
    d.queue.WriteBuffer(uniforms, 0, &staged, sizeof staged);
    r::prepare_sky(sky, v);
    r::prepare_water(d, water, v);
    for (r::Water::Slot& slot : water.bodies) slot.quiet = slot.quiet && !full;
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0;
    wgpu::RenderPassDescriptor clear{};
    clear.depthStencilAttachment = &depth;
    e.BeginRenderPass(&clear).End();
    r::encode_sky_tables(sky, pipelines, rec, e);
    r::encode_sky(sky, pipelines, rec, e, targets, frame);
    r::encode_water(water, pipelines, rec, e, targets, frame);
    r::encode_post(post, pipelines, rec, e, frame, pg, out.view);
    rec.end_frame(e);
    wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    rec.after_submit(d);
    return ge::gpu::read_now(d, out).rgba;
  };
  const auto apart = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    int most = 0;
    for (size_t i = 0; i < a.size(); ++i) most = std::max(most, std::abs(int(a[i]) - int(b[i])));
    return most;
  };
  shot(false, false);  // the eye settled
  const std::vector<uint8_t> still = shot(false, false);
  // Rings on both sides of the seam at x 256, one of them where a body went in half a second ago.
  gw::Wakes wakes;
  wakes.rings = {{.x = 254.5, .z = 254, .t0 = 4.6, .volume = 0.08, .size = 0.4, .body = 0},
                 {.x = 257, .z = 255, .t0 = 4.9, .volume = 0.08, .size = 0.4, .body = 0},
                 {.x = 256.2, .z = 254.5, .t0 = 5.5, .volume = 0.05, .size = 0.4, .body = 0}};
  wakes.rings.back().crater = 0.6;
  wakes.rings.back().depth = 0.3;
  for (int i = 0; i < 5; ++i) r::set_water_wakes(d, water, i, wakes, 0, v.time_s);
  const std::vector<uint8_t> whole = shot(false, false);
  CHECK(water.bodies[0].staged.wakes[3] == 1.0f);
  const std::vector<uint8_t> halves = shot(true, false);
  // Each half has a map of its own; the hidden whole and the pools behind the camera have none.
  const auto map = [&](size_t i) { return water.bodies[i].staged.wakes[3]; };
  CHECK(map(0) == 0 && map(1) > 0 && map(2) > 0 && map(1) != map(2) && map(3) == 0 && map(4) == 0);
  CHECK(apart(still, whole) > 40);
  CHECK(apart(whole, halves) <= 2);
  // Someone went in: no foam's code, no rain's, only the churn's; and the picture of all of it.
  CHECK(water.bodies[1].quiet && water.bodies[1].churns);
  CHECK(apart(halves, shot(true, true)) == 0);
  // The churn faded, its code is left out too.
  v.time_s = 10;
  const std::vector<uint8_t> faded = shot(true, false);
  CHECK(water.bodies[1].quiet && !water.bodies[1].churns);
  CHECK(apart(faded, shot(true, true)) == 0);
  CHECK(d.errors.load() == 0);
}
