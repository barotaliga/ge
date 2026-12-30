// engine/render/clouds.hpp's keys when the sky goes out of view and comes back, on a device: a
// gap in the view's clock keeps the key that stands while it serves and marches a slice of the
// next, never the whole of one; a gap it does not serve after (a minute, a light that turned, other
// layers) marches a whole key; and frames that show no sky make the shapes and a key ahead, a
// slice each, so the first frame that shows it marches none.
//
// ge:summary Tests for the cloud's keys kept over a gap, and made ahead of the sky's coming
// ge:keywords test render clouds cloud-dome key-frames encode_clouds encode_clouds_ahead gap hitch
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/clouds.hpp"
#include "render/frame.hpp"
#include "render/sky.hpp"

namespace {

namespace gr = ge::render;

constexpr uint32_t kW = 64, kH = 64;

struct Scene {
  ge::gpu::PipelineSet pipelines;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  gr::FrameGroup frame;
  gr::Sky sky;
  gr::CloudPass clouds;
  gr::FrameTargets targets;
  gr::FrameRecorder rec;
};

void make_scene(ge::gpu::Device& d, Scene& s) {
  s.uniforms =
      gr::make_buffer(d, "test.uniforms", sizeof(gr::FrameUniforms), wgpu::BufferUsage::Uniform);
  s.layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  gr::create_clouds(d, s.pipelines, s.clouds, s.layout);
  CHECK(s.pipelines.finish(d));
  ge::gpu::end_load(d);
  s.frame = gr::frame_group(d, s.layout, s.uniforms, s.sky);
  s.targets = gr::create_targets(d, "test", kW, kH);
  gr::bind_cloud_targets(d, s.clouds, s.targets);
  s.rec.init(d, "test.timer", 8);
}

gr::FrameView sky_view() {
  gr::FrameView v;
  v.pitch = 0.6;
  v.sun_elevation = 0.7;
  v.clouds.count = 1;
  v.clouds.layers[0].base_m = 1500;
  v.clouds.layers[0].top_m = 2200;
  v.clouds.layers[0].cover = 0.5;
  v.clouds.steps = 0.25;
  v.time_s = 10;
  return v;
}

// One frame, its sky in view or not.
void frame(ge::gpu::Device& d, Scene& s, const gr::FrameView& v, bool shown) {
  s.rec.begin_frame(d);
  gr::fill_uniforms(s.staged, v, kW, kH, nullptr);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  if (shown) {
    gr::encode_clouds(s.clouds, s.pipelines, s.rec, e, s.targets, s.frame, v, s.staged);
  } else {
    gr::encode_clouds_ahead(s.clouds, s.pipelines, s.rec, e, s.frame, v, s.staged);
  }
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
}

bool passed(const Scene& s, std::string_view name) {
  for (int i = 0; i < s.rec.stats.count; ++i) {
    const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
    if (p.name == name) return p.dispatches > 0;
  }
  return false;
}

}  // namespace

TEST(a_gap_keeps_the_key_that_stands) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  Scene s;
  make_scene(d, s);
  gr::FrameView v = sky_view();
  frame(d, s, v, true);
  const gr::CloudKeys& k = s.clouds.keys;
  CHECK(k.newer.set && k.newer.time_s == 10);  // the first frame: a whole key
  const uint32_t rows = s.clouds.size / 8;

  v.time_s = 15;  // back after five seconds
  frame(d, s, v, true);
  CHECK(k.newer.time_s == 10 && k.made <= rows / 8);
  // The next key is begun once a slice of it is due, marched in slices no smaller than
  // kLeastSlice and no larger than a frame's share, and takes over in its time.
  uint32_t last = k.made, slices = last > 0 ? 1 : 0;
  for (int i = 0; i < 220 && k.newer.time_s < 15; ++i) {
    v.time_s += 1.0 / 60;
    frame(d, s, v, true);
    const uint32_t made = k.newer.time_s < 15 ? k.made : rows;
    if (made > last) {
      CHECK(made - last >= gr::kLeastSlice && made - last <= rows / 8);
      ++slices;
    }
    last = made;
  }
  CHECK(slices == rows / gr::kLeastSlice);
  CHECK(k.newer.time_s >= 15 && k.newer.time_s < 15.3 && k.older.time_s == 10);

  v.time_s = 15 + gr::kKeyLasts + 5;  // too long: a whole key
  frame(d, s, v, true);
  CHECK(k.newer.time_s == v.time_s && k.older.time_s == v.time_s);
  v.time_s += 5;  // the light turned meanwhile
  v.sun_elevation = 0.8;
  frame(d, s, v, true);
  CHECK(k.newer.time_s == v.time_s);
  v.time_s += 0.01;  // other layers, no gap
  v.clouds.layers[0].base_m = 1600;
  frame(d, s, v, true);
  CHECK(k.newer.time_s == v.time_s);
  CHECK(d.errors.load() == 0);
}

TEST(a_key_is_made_ahead_of_the_sky) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  Scene s;
  make_scene(d, s);
  gr::FrameView v = sky_view();
  const gr::CloudKeys& k = s.clouds.keys;
  const double began = v.time_s;
  frame(d, s, v, false);
  CHECK(s.clouds.shapes_made && !k.making.set);  // the shapes alone
  uint32_t frames = 0, most = 0, last = 0;
  while (!k.newer.set && frames < 200) {
    v.time_s += 0.005;
    frame(d, s, v, false);
    most = std::max(most, k.made > last ? k.made - last : 0);
    last = k.made;
    ++frames;
  }
  const uint32_t rows = s.clouds.size / 8;
  CHECK(k.newer.set && k.newer.time_s > began);
  CHECK(frames <= gr::kAheadFrames && most <= (rows + gr::kAheadFrames - 1) / gr::kAheadFrames);

  v.time_s += 0.005;
  frame(d, s, v, false);
  CHECK(!passed(s, "clouds.ahead"));  // it stands: nothing is due
  const double made = k.newer.time_s;
  v.time_s += 5;
  frame(d, s, v, false);
  v.time_s += 0.005;
  frame(d, s, v, true);  // the sky comes into view
  CHECK(k.newer.time_s == made);
  CHECK(k.made == 0);

  v.time_s += gr::kKeyRenew + 1;
  frame(d, s, v, false);
  CHECK(passed(s, "clouds.ahead") && k.making.set && k.newer.time_s == made);
  v.clouds.count = 0;
  frame(d, s, v, false);
  CHECK(!k.newer.set && !passed(s, "clouds.ahead"));
  CHECK(d.errors.load() == 0);
}
