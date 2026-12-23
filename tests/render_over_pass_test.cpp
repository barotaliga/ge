// engine/render/frame.hpp's OverPass: explosions laid over the picture from a coarse march, flames
// and lightning drawn into one shared pass give the picture their own passes give, byte for byte
// (the rectangles the fire is laid in do not clip what is drawn after it); the frame opens one
// render pass for them; and with nothing to draw the shared pass keeps an empty row and changes
// nothing.
//
// ge:summary Tests for the see-through draws sharing one pass: the same picture, fewer passes
// ge:keywords test render over-pass shared-pass joined-passes explosions flames bolts scissor
// ge:skill render testing
#include <cstdint>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/bolts.hpp"
#include "render/explosions.hpp"
#include "render/flame.hpp"
#include "render/frame.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"

namespace {

namespace r = ge::render;

constexpr uint32_t kW = 96, kH = 64;

struct Scene {
  ge::gpu::PipelineSet pipelines;
  r::FrameTargets targets;
  wgpu::Buffer uniforms;
  r::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  r::FrameGroup frame;
  wgpu::BindGroup post_group;
  r::Sky sky;
  r::Post post;
  r::Explosions explosions;
  r::Flames flames;
  r::Bolts bolts;
  r::FrameRecorder rec;
  ge::gpu::Target out;
};

void make_scene(ge::gpu::Device& d, Scene& s) {
  s.targets = r::create_targets(d, "test", kW, kH);
  s.uniforms =
      r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  s.layout = r::frame_layout(d);
  r::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  r::ExplosionSettings halved;
  halved.coarse_from[0] = kW;
  r::create_explosions(d, s.pipelines, s.explosions, s.layout, halved);
  r::create_flames(d, s.pipelines, s.flames, s.layout);
  r::create_bolts(d, s.pipelines, s.bolts, s.layout, 16);
  r::create_post(d, s.pipelines, s.post, s.layout, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(s.pipelines.finish(d));
  ge::gpu::end_load(d);
  s.frame = r::frame_group(d, s.layout, s.uniforms, s.sky);
  s.post_group = r::post_group(d, s.post, s.targets.hdr_view);
  r::bind_explosion_targets(d, s.explosions, s.targets);
  r::bind_flame_targets(d, s.flames, s.targets);
  s.rec.init(d, "test.timer", 16);
  s.out = ge::gpu::create_target(d, "test.final", kW, kH);
}

enum class How : uint8_t { apart, shared };

// The sky with, when `lit`, a blast in the middle of the picture, a flame left of it and a bolt
// right of it: both outside the rectangle the blast is laid in.
ge::gpu::Image draw(ge::gpu::Device& d, Scene& s, How how, bool lit) {
  r::FrameView v;
  v.eye[1] = 2;
  v.sun_elevation = 0.1;
  v.sun_azimuth = 2.5;
  v.altitude_m = 1000;
  v.time_s = 0.1;
  std::vector<r::Blast> blasts;
  std::vector<r::Flame> flames;
  std::vector<r::BoltSegment> bolts;
  if (lit) {
    r::Blast b;
    b.at[1] = 2;
    b.at[2] = 25;
    b.seed = 5;
    blasts.push_back(b);
    const double base[3] = {-5, 1.5, 10};
    flames.push_back(r::bonfire_flame(base, 3));
    bolts.push_back({{5, 0, 10}, 0.05f, {5, 5, 10}, 1e6f});
  }
  s.rec.begin_frame(d);
  r::fill_uniforms(s.staged, v, kW, kH);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  r::prepare_sky(s.sky, v);
  r::prepare_explosions(d, s.explosions, blasts, v, kW, kH);
  r::prepare_flames(d, s.flames, flames, v);
  r::prepare_bolts(d, s.bolts, bolts, v, kH);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  r::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = s.targets.hdr_view;
  colours[1].view = s.targets.motion_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
  }
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = s.targets.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 0;  // reversed z: the far end
  wgpu::RenderPassDescriptor clear{};
  clear.colorAttachmentCount = 2;
  clear.colorAttachments = colours;
  clear.depthStencilAttachment = &depth;
  s.rec.render(e, clear, "clear").End();
  r::encode_sky(s.sky, s.pipelines, s.rec, e, s.targets, s.frame);
  if (how == How::apart) {
    r::encode_explosions(s.explosions, s.pipelines, s.rec, e, s.targets, s.frame);
    r::encode_flames(s.flames, s.pipelines, s.rec, e, s.targets, s.frame);
    r::encode_bolts(s.bolts, s.pipelines, s.rec, e, s.targets, s.frame);
  } else {
    r::encode_explosion_march(s.explosions, s.pipelines, s.rec, e, s.frame);
    r::OverPass over{s.rec, e, s.targets, "over"};
    r::draw_explosions(s.explosions, s.pipelines, over, s.frame);
    r::draw_flames(s.flames, s.pipelines, over, s.frame);
    r::draw_bolts(s.bolts, s.pipelines, over, s.frame);
    over.end();
  }
  r::encode_post(s.post, s.pipelines, s.rec, e, s.frame, s.post_group, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  return ge::gpu::read_now(d, s.out);
}

int rows_named(const r::FrameRecorder& rec, std::string_view name) {
  int n = 0;
  for (int i = 0; i < rec.stats.count; ++i)
    n += rec.stats.passes[static_cast<size_t>(i)].name == name ? 1 : 0;
  return n;
}

// Pixels of columns [x0, x1) that differ.
int changed(const ge::gpu::Image& a, const ge::gpu::Image& b, uint32_t x0, uint32_t x1) {
  int n = 0;
  for (uint32_t y = 0; y < a.height; ++y)
    for (uint32_t x = x0; x < x1; ++x)
      for (size_t c = 0; c < 3; ++c) {
        const size_t i = (static_cast<size_t>(y) * a.width + x) * 4 + c;
        if (a.rgba[i] == b.rgba[i]) continue;
        ++n;
        break;
      }
  return n;
}

}  // namespace

TEST(see_through_kinds_in_one_pass_give_the_picture_of_their_own_passes) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  Scene s;
  make_scene(d, s);
  const ge::gpu::Image bare = draw(d, s, How::apart, false);
  const ge::gpu::Image apart = draw(d, s, How::apart, true);
  const int apart_rows = s.rec.stats.count;
  // Each of the three is in the picture, the flame and the bolt outside the blast's rectangle.
  CHECK(s.explosions.rect_count == 1);
  const r::ScreenRect& rect = s.explosions.rects[0];
  CHECK(changed(bare, apart, rect.x0, rect.x1) > 20);
  CHECK(changed(bare, apart, 0, rect.x0) > 5);
  CHECK(changed(bare, apart, rect.x1, kW) > 5);
  const ge::gpu::Image shared = draw(d, s, How::shared, true);
  CHECK(shared.rgba == apart.rgba);
  // explosions, explosions.up, flames, bolts -> explosions, over.
  CHECK(s.rec.stats.count == apart_rows - 2);
  CHECK(rows_named(s.rec, "over") == 1);
  // The GPU's times it read are the frame's before, under that frame's own names.
  if (s.rec.timed) {
    const r::FrameStats& t = s.rec.stats;
    CHECK(t.timed_count == apart_rows && t.timed_frame == 2);
    bool flames = false;
    for (int i = 0; i < t.timed_count; ++i)
      flames |= std::string_view(t.timed[static_cast<size_t>(i)].name) == "flames";
    CHECK(flames);
  }
  // Nothing to draw: the row is kept and the picture is the bare one.
  CHECK(draw(d, s, How::shared, false).rgba == bare.rgba);
  CHECK(rows_named(s.rec, "over") == 1);
  CHECK(d.errors.load() == 0);
}
