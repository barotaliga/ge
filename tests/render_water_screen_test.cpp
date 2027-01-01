// WHAT THE WATER MAY MIRROR (render/water.hpp's WaterQuality::screen), on a device: a bright box
// stands over the far side of a pool, drawn on the screen like a player would be. With the switch
// on it lies in the water before it; with it off no pixel of the water knows of it, seen from over
// the water, under a roof, at the quality with no fine march, on a river, from under the
// surface and from the air under a pool with no floor; and the room's cube is what the water
// mirrors in its place.
// With Snell's window shut (WaterQuality::window) nothing over the water shows from under it but
// the light that falls on it.
//
// ge:summary Tests that with the switch off the water mirrors nothing off the finished screen
// ge:keywords test render water reflection screen water-quality fair competition room-probe river
// ge:keywords water-below glance march
// ge:skill render water testing
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/water.hpp"
#include "render/water_stream.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;

constexpr uint32_t kW = 64, kH = 64;

// The box: a face across the middle of the screen, 20 m off at a near plane of 0.1 m.
constexpr const char* kBox = R"(
@vertex fn vs(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let p = array<vec2f, 6>(vec2f(-1, -1), vec2f(1, -1), vec2f(-1, 1), vec2f(-1, 1), vec2f(1, -1),
                          vec2f(1, 1))[i];
  return vec4f(p.x * 0.5, p.y * 0.12 + 0.0, 0.005, 1.0);
}
@fragment fn fs() -> @location(0) vec4f { return vec4f(20000.0, 0.0, 0.0, 1.0); }
)";

// A pool or a river on a device, a frame of it at a time.
struct Scene {
  ge::gpu::Device& d;
  ge::gpu::PipelineSet pipelines;
  r::FrameTargets targets;
  wgpu::Buffer uniforms;
  wgpu::BindGroupLayout layout;
  r::Sky sky;
  r::Water water;
  r::Post post;
  uint32_t p_box = 0;
  r::FrameGroup frame;
  wgpu::BindGroup over, under;
  r::FrameRecorder rec;
  ge::gpu::Target out;
  gw::World world;
  r::StreamMesh river;

  explicit Scene(ge::gpu::Device& device, gw::World w)
      : d(device), targets(r::create_targets(device, "test", kW, kH)), world(std::move(w)) {
    uniforms =
        r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
    layout = r::frame_layout(d);
    r::create_sky(d, pipelines, sky, uniforms, layout);
    r::create_water(d, pipelines, water, layout);
    r::create_post(d, pipelines, post, layout, wgpu::TextureFormat::RGBA8Unorm);
    const wgpu::ShaderModule module = ge::gpu::create_shader(d, kBox, "test.box");
    wgpu::ColorTargetState colour{};
    colour.format = r::kHdrFormat;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs";
    fragment.targetCount = 1;
    fragment.targets = &colour;
    wgpu::DepthStencilState depth{};
    depth.format = r::kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "test.box";
    desc.layout = r::make_pipeline_layout(d, "test.box", {});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    p_box = pipelines.add_render(d, desc);
    CHECK(pipelines.finish(d));
    ge::gpu::end_load(d);
    frame = r::frame_group(d, layout, uniforms, sky);
    r::create_water_targets(d, water, targets);
    over = r::post_group(d, post, targets.hdr_view);
    under = r::post_group(d, post, water.below_view);
    rec.init(d, "test.timer", 9);
    out = ge::gpu::create_target(d, "test.final", kW, kH);
  }

  // The frame from (`y`, `pitch`) with the box in it or not, through the surface's own layer from
  // under the water.
  std::vector<uint8_t> shot(double y, double pitch, bool box, bool below = false) {
    r::FrameView v;
    v.eye[0] = 256;
    v.eye[1] = y;
    v.eye[2] = 256;
    v.pitch = pitch;
    v.near_m = 0.1;
    v.sun_elevation = 0.5;
    v.time_s = 3;
    r::FrameUniforms staged{};
    rec.begin_frame(d);
    r::fill_uniforms(staged, v, kW, kH);
    d.queue.WriteBuffer(uniforms, 0, &staged, sizeof staged);
    r::prepare_sky(sky, v);
    r::prepare_water(d, water, v);
    if (!river.indices.empty()) r::prepare_water_streams(d, water, river, world);
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0;
    wgpu::RenderPassColorAttachment face{};
    face.view = targets.hdr_view;
    face.loadOp = wgpu::LoadOp::Clear;
    face.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor stands{};
    stands.colorAttachments = &face;
    stands.colorAttachmentCount = 1;
    stands.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = e.BeginRenderPass(&stands);
    if (box) {
      pass.SetPipeline(pipelines.render(p_box));
      pass.Draw(6);
    }
    pass.End();
    r::encode_sky_tables(sky, pipelines, rec, e);
    r::encode_sky(sky, pipelines, rec, e, targets, frame);
    r::encode_water(water, pipelines, rec, e, targets, frame);
    r::encode_post(post, pipelines, rec, e, frame, below ? under : over, out.view);
    rec.end_frame(e);
    wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    rec.after_submit(d);
    return ge::gpu::read_now(d, out).rgba;
  }

  // How many pixels of the rows [`from`, `to`) the box's coming into the room changes.
  int moved(double y, double pitch, uint32_t from, uint32_t to, bool below = false) {
    const std::vector<uint8_t> with = shot(y, pitch, true, below);
    const std::vector<uint8_t> without = shot(y, pitch, false, below);
    int n = 0;
    for (size_t k = size_t{from} * kW * 4; k < size_t{to} * kW * 4; k += 4) {
      n += !std::equal(with.begin() + static_cast<std::ptrdiff_t>(k),
                       with.begin() + static_cast<std::ptrdiff_t>(k + 4),
                       without.begin() + static_cast<std::ptrdiff_t>(k));
    }
    return n;
  }
};

gw::World pool() {
  gw::World world(ge::wind::Field{});
  gw::add_ocean(world, 0);
  return world;
}

// The rows of the water before the box: under its foot, and what the surface's bend reads of it.
constexpr uint32_t kFoot = 42;

}  // namespace

TEST(a_box_on_the_screen_is_in_no_water_with_the_switch_off) {
  auto device = ge::test::test_device();
  if (!device) return;
  for (const bool roofed : {false, true}) {
    Scene s(*device, pool());
    r::WaterDraw draw;
    draw.open_sky = roofed ? 0 : 1;
    draw.room = roofed ? 0.3 : 0;
    r::add_water_body(s.d, s.water, s.world.bodies[0], draw);
    for (const bool reflect : {true, false}) {
      s.water.quality.reflect = reflect;
      s.water.quality.screen = true;
      const int on = s.moved(2, 0, kFoot, kH);
      s.water.quality.screen = false;
      const int off = s.moved(2, 0, kFoot, kH);
      CHECK_MSG(on > 50, std::to_string(on) + " pixels of the water mirror the box");
      CHECK_MSG(off == 0, std::to_string(off) + " pixels of the water still mirror the box");
    }
    // From under the water, looking level: the surface over the eye mirrors the box in the water.
    s.water.quality = {};
    const int on = s.moved(-2, 0, 0, 22, true);
    s.water.quality.screen = false;
    const int off = s.moved(-2, 0, 0, 22, true);
    CHECK_MSG(on > 50, std::to_string(on) + " pixels of the underside mirror the box");
    CHECK_MSG(off == 0, std::to_string(off) + " pixels of the underside still mirror the box");
  }
  CHECK(device->errors.load() == 0);
}

TEST(a_box_on_the_screen_is_in_no_river_with_the_switch_off) {
  auto device = ge::test::test_device();
  if (!device) return;
  gw::World world(ge::wind::Field{});
  const std::vector<gw::ChannelPoint> line{{256, 250, 0, 60, 1.5}, {256, 300, 0, 60, 1.5}};
  gw::add_river(world, line, 0.2);
  Scene s(*device, std::move(world));
  r::build_water_streams(s.world, 3, s.river, 1.0);
  CHECK(!s.river.indices.empty());
  const int on = s.moved(2, 0, kFoot, kH);
  s.water.quality.screen = false;
  const int off = s.moved(2, 0, kFoot, kH);
  CHECK_MSG(on > 50, std::to_string(on) + " pixels of the river mirror the box");
  CHECK_MSG(off == 0, std::to_string(off) + " pixels of the river still mirror the box");
  CHECK(device->errors.load() == 0);
}

// Looking up from under the water with its window shut (WaterQuality::window off): nothing that
// stands over the water changes a pixel of the surface, and no ring is drawn where the window was.
TEST(nothing_over_the_water_shows_from_under_it_with_the_window_shut) {
  auto device = ge::test::test_device();
  if (!device) return;
  Scene s(*device, pool());
  r::add_water_body(s.d, s.water, s.world.bodies[0]);
  s.water.quality.screen = false;
  const int on = s.moved(-2, 1.2, 0, kH, true);
  s.water.quality.window = false;
  const int off = s.moved(-2, 1.2, 0, kH, true);
  CHECK_MSG(on > 50, std::to_string(on) + " pixels of the window show the box");
  CHECK_MSG(off == 0, std::to_string(off) + " pixels of the shut surface still know of the box");
  // The steepest step from a pixel to the one under it, the window's rim across the view.
  const auto step = [&] {
    const std::vector<uint8_t> seen = s.shot(-2, 0.72, false, true);
    int most = 0;
    for (size_t k = size_t{kW} * 4; k < seen.size(); k += 4)
      most = std::max(most, std::abs(int{seen[k + 1]} - int{seen[k + 1 - size_t{kW} * 4]}));
    return most;
  };
  const int shut = step();
  s.water.quality.window = true;
  const int open = step();
  CHECK_MSG(shut * 3 < open, "a step of " + std::to_string(shut) + " shut, " +
                                 std::to_string(open) + " at the window's rim");
  CHECK(device->errors.load() == 0);
}

// The light over the shut surface lies on it where it falls: a grid bright on one side of the pool
// and dark on the other shows that side bright, and turned round the other.
TEST(the_shut_surface_is_bright_where_light_falls_on_the_water) {
  auto device = ge::test::test_device();
  if (!device) return;
  gw::World world(ge::wind::Field{});
  gw::Hull h;
  h.planes = {{0, 1, 0, 0},     {0, -1, 0, 6},  {1, 0, 0, 260},
              {-1, 0, 0, -252}, {0, 0, 1, 264}, {0, 0, -1, -252}};
  const std::vector<gw::Hull> hulls{h};
  gw::Body& b = world.bodies[static_cast<size_t>(gw::add_volume(world, hulls))];
  b.level = 0;
  b.box[0] = b.box[1] = 252;
  b.box[2] = 260;
  b.box[3] = 264;
  Scene s(*device, std::move(world));
  r::WaterDraw draw;
  draw.room = 0.3;
  draw.open_sky = 0;
  r::add_water_body(s.d, s.water, s.world.bodies[0], draw);
  s.water.quality.screen = false;
  s.water.quality.window = false;
  const auto lit = [&](float left, float right) {
    ge::relight::PoolLight grid;
    grid.nx = 2;
    grid.nz = 1;
    grid.points.resize(2);
    const float light[6] = {left, left, left, right, right, right};
    r::set_water_light(s.water, 0, r::show_pool(grid, light, 1, 0));
    const std::vector<uint8_t> seen = s.shot(-2, 1.2, false, true);
    int sum[2] = {0, 0};
    for (size_t k = 0; k < seen.size(); k += 4) sum[(k / 4) % kW >= kW / 2] += seen[k + 1];
    return sum[1] - sum[0];
  };
  const int one = lit(0.02f, 1), other = lit(1, 0.02f);
  CHECK_MSG(one * other < 0 && std::abs(one - other) > int{kW * kH},
            "right less left " + std::to_string(one) + ", turned round " + std::to_string(other));
  CHECK(device->errors.load() == 0);
}

// Water hung over open air, its underside seen from the hall under it: the hall is mirrored in it.
TEST(a_box_on_the_screen_is_in_no_underside_with_the_switch_off) {
  auto device = ge::test::test_device();
  if (!device) return;
  gw::World world(ge::wind::Field{});
  gw::Hull h;
  h.planes = {{0, 1, 0, 1},     {0, -1, 0, 0},  {1, 0, 0, 296},
              {-1, 0, 0, -216}, {0, 0, 1, 336}, {0, 0, -1, -236}};
  const std::vector<gw::Hull> hulls{h};
  gw::Body& b = world.bodies[static_cast<size_t>(gw::add_volume(world, hulls))];
  b.level = 1;
  b.box[0] = 216;
  b.box[1] = 236;
  b.box[2] = 296;
  b.box[3] = 336;
  Scene s(*device, std::move(world));
  r::WaterDraw draw;
  draw.room = 0.3;
  draw.open_sky = 0;
  draw.open_below = true;
  r::add_water_body(s.d, s.water, s.world.bodies[0], draw);
  const int on = s.moved(-2, 0, 0, 22);
  s.water.quality.screen = false;
  const int off = s.moved(-2, 0, 0, 22);
  CHECK_MSG(on > 50, std::to_string(on) + " pixels of the underside mirror the box");
  CHECK_MSG(off == 0, std::to_string(off) + " pixels of the underside still mirror the box");
  CHECK(device->errors.load() == 0);
}

// The room's cube, which a game draws with the level alone, is what the water mirrors instead.
TEST(the_rooms_cube_stands_in_for_the_screen_in_the_water) {
  auto device = ge::test::test_device();
  if (!device) return;
  Scene s(*device, pool());
  r::add_water_body(s.d, s.water, s.world.bodies[0]);
  s.water.quality.screen = false;
  const std::vector<uint8_t> bare = s.shot(2, 0, true);
  // One texel a face is a blank: two, green, 5 m from the eye every way.
  wgpu::TextureDescriptor desc{};
  desc.label = "test.cube";
  desc.size = {2, 2, 6};
  desc.format = r::kHdrFormat;
  desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  const wgpu::Texture cube = s.d.device.CreateTexture(&desc);
  constexpr uint16_t kGreen[4] = {0, 0x70E2, 0, 0x4500};  // half floats: 10000 of green, 5
  std::vector<uint16_t> texels;
  for (int i = 0; i < 24; ++i) texels.insert(texels.end(), kGreen, kGreen + 4);
  wgpu::TexelCopyTextureInfo to{};
  to.texture = cube;
  wgpu::TexelCopyBufferLayout rows{};
  rows.bytesPerRow = 16;
  rows.rowsPerImage = 2;
  s.d.queue.WriteTexture(&to, texels.data(), texels.size() * sizeof(uint16_t), &rows, &desc.size);
  wgpu::TextureViewDescriptor as{};
  as.dimension = wgpu::TextureViewDimension::Cube;
  const wgpu::TextureView view = cube.CreateView(&as);
  r::set_water_probe(s.d, s.water, &view);
  const std::vector<uint8_t> green = s.shot(2, 0, true);
  long more = 0;
  for (size_t k = size_t{kFoot} * kW * 4; k < green.size(); k += 4)
    more += int{green[k + 1]} - int{bare[k + 1]};
  CHECK_MSG(more > 5L * kW * (kH - kFoot), std::to_string(more) + " of green more in the water");
  CHECK(s.moved(2, 0, kFoot, kH) == 0);
  CHECK(s.d.errors.load() == 0);
}
