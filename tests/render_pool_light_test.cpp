// engine/render/pool_light: a pool's irradiance packed as the walls beside it show theirs (brighter
// by `bright`, opened up in the dark by `dark`); and on a device, a slime, a lava and a water lit
// red on one side and blue on the other show it there, take the grey share again when the grid is
// taken away, and a grid of that same grey is the same picture.
//
// ge:summary Tests for the living light drawn on liquids: packing, and each kind lit by its grid
// ge:keywords test render pool-light show_pool set_water_light set_liquid_light slime lava water
// ge:skill render water testing
#include "render/pool_light.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "relight/store.hpp"
#include "render/frame.hpp"
#include "render/liquid.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/water.hpp"
#include "water/liquids.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;
namespace rl = ge::relight;

// A box of still `name` (empty: water) 20 m across round (256, 256), its top at 1 m.
gw::World pool(const std::string& name) {
  gw::World world{ge::wind::Field{}};
  gw::Hull h;
  h.planes = {{0, 1, 0, 1},     {0, -1, 0, 2},  {1, 0, 0, 266},
              {-1, 0, 0, -246}, {0, 0, 1, 266}, {0, 0, -1, -246}};
  const std::vector<gw::Hull> hulls{h};
  const int i =
      name.empty() ? gw::add_volume(world, hulls) : gw::add_volume(world, hulls, gw::liquid(name));
  gw::Body& b = world.bodies[static_cast<size_t>(i)];
  b.level = 1;
  b.box[0] = b.box[1] = 246;
  b.box[2] = b.box[3] = 266;
  gw::lay_waves(world, i, 20);
  return world;
}

// A grid of 9 x 9 points, each `at(share of the way along x)`.
template <class F>
r::PoolGpu grid(F at) {
  rl::PoolLight p;
  p.nx = p.nz = 9;
  p.points.resize(81);
  std::vector<float> light;
  for (int j = 0; j < 9; j++)
    for (int i = 0; i < 9; i++)
      for (const float c : at(static_cast<float>(i) / 8)) light.push_back(c);
  return r::show_pool(p, light, 1, 0);
}

}  // namespace

TEST(a_pools_light_is_shown_as_the_walls_beside_it) {
  rl::PoolLight p;
  p.nx = 2;
  p.nz = 1;
  p.points.resize(2);
  const std::vector<float> light{1, 0.5f, 0.25f, 0.01f, 0.01f, 0.01f};
  const r::PoolGpu plain = r::show_pool(p, light, 2, 0);
  CHECK(plain.info[0] == 2 && plain.info[1] == 1 && plain.info[2] == 1);
  const float twice[3] = {2, 1, 0.5f};
  CHECK(plain.light[0] == rl::pack_light(twice));
  // Dark corners are opened: the dim point by near all of `dark`, the bright one hardly.
  const r::PoolGpu open = r::show_pool(p, light, 2, 1);
  const float dim[3] = {0.035f, 0.035f, 0.035f};
  CHECK(open.light[1] == rl::pack_light(dim));
  // Light that is not this pool's lays no grid.
  CHECK(r::show_pool(p, std::span(light).first(3), 1, 0).info[2] == 0);
  CHECK(r::show_pool({}, {}, 1, 0).info[2] == 0);
}

TEST(each_liquid_shows_the_light_where_it_falls) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  constexpr uint32_t kW = 96, kH = 64;
  ge::gpu::PipelineSet pipelines;
  r::FrameTargets targets = r::create_targets(d, "test", kW, kH);
  wgpu::Buffer uniforms =
      r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  wgpu::BindGroupLayout layout = r::frame_layout(d);
  r::Sky sky;
  r::create_sky(d, pipelines, sky, uniforms, layout);
  r::Liquids liquids;
  r::create_liquid(d, pipelines, liquids, layout);
  r::Water water;
  r::create_water(d, pipelines, water, layout);
  r::Post post;
  r::create_post(d, pipelines, post, layout, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(pipelines.finish(d));
  ge::gpu::end_load(d);
  auto frame = r::frame_group(d, layout, uniforms, sky);
  r::create_liquid_targets(d, liquids, targets);
  r::create_water_targets(d, water, targets);
  wgpu::BindGroup pg = r::post_group(d, post, targets.hdr_view);
  const ge::gpu::Target out = ge::gpu::create_target(d, "test.final", kW, kH);
  r::FrameView v;
  v.eye[0] = 256;
  v.eye[1] = 8;
  v.eye[2] = 240;
  v.pitch = -0.6;
  v.sun_elevation = -0.6;
  v.time_s = 2;
  v.adapt_cd = 200;

  const std::vector<std::string> kinds{"slime-gel", "slime-sludge", "lava-crusted", ""};
  for (size_t k = 0; k < kinds.size(); k++) {
    const bool wet = kinds[k].empty();
    const gw::World world = pool(kinds[k]);
    int at = 0;
    if (wet) {
      r::WaterDraw draw;
      draw.open_sky = 0;
      draw.room = 0.5;
      at = r::add_water_body(d, water, world.bodies[0], draw);
    } else {
      r::LiquidLook look = *r::find_liquid_look(kinds[k]);
      look.open_sky = 0;
      look.room = 0.5;
      at = r::add_liquid_body(d, liquids, world.bodies[0], look, 0, 0, 20);
    }
    const auto lay = [&](const r::PoolGpu& light) {
      if (wet) {
        r::set_water_light(water, at, light);
      } else {
        r::set_liquid_light(liquids, at, light);
      }
    };
    const auto shot = [&] {
      r::FrameRecorder rec;
      rec.init(d, "test.timer", 16);
      r::FrameUniforms staged{};
      rec.begin_frame(d);
      r::fill_uniforms(staged, v, kW, kH);
      d.queue.WriteBuffer(uniforms, 0, &staged, sizeof staged);
      r::prepare_sky(sky, v);
      for (size_t i = 0; i < liquids.bodies.size(); i++)
        liquids.bodies[i].hidden = wet || i != static_cast<size_t>(at);
      r::prepare_liquid(d, liquids, v);
      r::prepare_water(d, water, v);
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
      if (wet) {
        r::encode_water(water, pipelines, rec, e, targets, frame);
      } else {
        r::encode_liquid(liquids, pipelines, rec, e, targets, frame);
      }
      r::encode_post(post, pipelines, rec, e, frame, pg, out.view);
      rec.end_frame(e);
      wgpu::CommandBuffer c = e.Finish();
      d.queue.Submit(1, &c);
      rec.after_submit(d);
      return ge::gpu::read_now(d, out).rgba;
    };
    shot();  // the eye settled
    const std::vector<uint8_t> grey = shot();
    CHECK(grey.size() == size_t{kW} * kH * 4);
    if (grey.size() != size_t{kW} * kH * 4) return;
    lay(grid([](float) { return std::vector<float>{0.5f, 0.5f, 0.5f}; }));
    const std::vector<uint8_t> same = shot();
    int off = 0;
    for (size_t i = 0; i < grey.size(); i++) off = std::max(off, std::abs(grey[i] - same[i]));
    CHECK(off <= 1);

    lay(grid([](float x) { return std::vector<float>{2 * (1 - x), 0.1f, 2 * x}; }));
    const std::vector<uint8_t> sides = shot();
    // Red less blue over the pool's two sides, against the grey picture's.
    double tint[2] = {0, 0};
    for (uint32_t y = kH / 3; y < kH; y++) {
      for (uint32_t x = 0; x < kW; x++) {
        const size_t p = (size_t{y} * kW + x) * 4;
        tint[x < kW / 2 ? 0 : 1] += (sides[p] - sides[p + 2]) - (grey[p] - grey[p + 2]);
      }
    }
    constexpr uint32_t kHalf = kW / 2 * (kH - kH / 3);
    for (double& t : tint) t /= kHalf;
    std::printf("%s: %.2f %.2f\n", wet ? "water" : kinds[k].c_str(), tint[0], tint[1]);
    // The plan's x runs left or right on the screen as the view is turned: one side red, one blue.
    CHECK(tint[0] * tint[1] < 0 && std::fabs(tint[0] - tint[1]) > 3);

    lay({});
    CHECK(shot() == grey);
  }
  CHECK(d.errors.load() == 0);
  CHECK(d.pipelines_after_load == 0);
}
