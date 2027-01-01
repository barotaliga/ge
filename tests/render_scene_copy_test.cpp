// engine/render/scene_copy.hpp: on a device, over a frame cleared to one colour with a wall across
// the whole view: a box behind the wall leaves the copies as they were, one in front of it (a
// corner of the view is enough) or of open sky has the whole frame copied, bit for bit; a box read
// only by the surfaces inside it needs one of them there, the eye in it or not; the copy is
// made outright for some frames once one has shown; it is
// made outright, and a box's own draw drawn, for an eye in or beside a box, with no box, and when
// it is asked for; with no validation error.
//
// ge:summary Tests for the scene's copy under a liquid: made only when a box shows
// ge:keywords test render scene-copy draw_shown occlusion indirect-dispatch hidden-water
// ge:skill render testing
#include <algorithm>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/scene_copy.hpp"
#include "render/sky.hpp"

namespace {

namespace r = ge::render;

constexpr uint32_t kW = 100, kH = 60;  // no whole number of workgroups

struct Scene {
  ge::gpu::PipelineSet pipelines;
  r::FrameTargets targets;
  wgpu::Buffer uniforms;
  wgpu::BindGroupLayout layout;
  r::FrameGroup frame;
  r::Sky sky;
  r::SceneCopy copy;
  r::FrameRecorder rec;
  wgpu::RenderPipeline own;  // a draw of each box's own: one more red on every pixel
  wgpu::Texture tally;
  std::vector<bool> drawn;  // whether each box's own draw ran, the last frame
};

constexpr uint32_t kTally = 8;  // px a side, a column a box

void create_own(ge::gpu::Device& d, Scene& s) {
  const wgpu::ShaderModule m = ge::gpu::create_shader(d, R"(
@vertex fn vs(@builtin(vertex_index) v: u32) -> @builtin(position) vec4f {
  return vec4f(f32(v & 1u) * 4.0 - 1.0, f32(v >> 1u) * 4.0 - 1.0, 0.5, 1.0);
}
@fragment fn fs() -> @location(0) vec4f { return vec4f(1.0); }
)",
                                                      "test.own");
  wgpu::ColorTargetState target{};
  target.format = wgpu::TextureFormat::RGBA16Float;
  wgpu::FragmentState fragment{};
  fragment.module = m;
  fragment.entryPoint = "fs";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.vertex.module = m;
  desc.vertex.entryPoint = "vs";
  desc.fragment = &fragment;
  s.own = d.device.CreateRenderPipeline(&desc);
  s.tally = r::make_texture(d, "test.tally", kTally, kTally, 1, wgpu::TextureFormat::RGBA16Float,
                            wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
}

// One frame: the picture cleared to `red` behind a wall `wall` m off (0: none), then the copy.
// Whether the whole frame was copied; a copy in part fails the test.
bool copied(ge::gpu::Device& d, Scene& s, double red, double wall,
            const std::vector<r::ViewBox>& boxes, bool ask = false, bool late = false) {
  r::FrameView v;
  v.eye[0] = 100;
  v.eye[1] = 5;
  v.eye[2] = 100;
  r::FrameUniforms staged{};
  r::fill_uniforms(staged, v, kW, kH);
  d.queue.WriteBuffer(s.uniforms, 0, &staged, sizeof staged);
  float z = 0;
  if (wall > 0) {
    const float p[4] = {0, 0, static_cast<float>(wall), 1};
    float c[4];
    r::transform(r::camera_matrices(v, double{kW} / kH).view_proj, p, c);
    z = c[2] / c[3];
  }
  r::stage_scene_copy(d, s.copy, boxes, v.eye, ask);
  s.rec.begin_frame(d);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  wgpu::RenderPassColorAttachment colour{};
  colour.view = s.targets.hdr_view;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.clearValue = {red, 0, 0, 1};
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = s.targets.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = z;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  desc.depthStencilAttachment = &depth;
  s.rec.render(e, desc, "scene").End();
  r::encode_scene_copy(s.copy, s.pipelines, s.rec, e, s.targets, s.frame.water, "copy", late);
  wgpu::RenderPassColorAttachment tally{};
  tally.view = s.tally.CreateView();
  tally.loadOp = wgpu::LoadOp::Clear;
  tally.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor own{};
  own.colorAttachmentCount = 1;
  own.colorAttachments = &tally;
  wgpu::RenderPassEncoder pass = s.rec.render(e, own, "own");
  pass.SetPipeline(s.own);
  for (uint32_t i = 0; i < boxes.size(); ++i) {
    pass.SetScissorRect(i, 0, 1, kTally);
    r::draw_shown(s.copy, pass, s.rec, i, 3);
  }
  pass.End();
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  CHECK(s.rec.stats.count == 3);  // the test and the copy are one row

  const std::vector<float> t0 =
      r::read_red(d, s.tally, 0, kTally, kTally, wgpu::TextureFormat::RGBA16Float);
  s.drawn.clear();
  for (size_t i = 0; i < boxes.size(); ++i) s.drawn.push_back(t0[i] > 0);

  const std::vector<float> r0 =
      r::read_red(d, s.copy.colour, 0, kW, kH, wgpu::TextureFormat::RGBA16Float);
  const std::vector<float> z0 =
      r::read_red(d, s.copy.depth, 0, kW, kH, wgpu::TextureFormat::R32Float);
  const auto is = [](float want) { return [want](float x) { return x == want; }; };
  const auto n = std::count_if(r0.begin(), r0.end(), is(static_cast<float>(red)));
  CHECK(n == 0 || n == static_cast<std::ptrdiff_t>(r0.size()));
  if (n > 0) CHECK(std::all_of(z0.begin(), z0.end(), is(z)));
  return n > 0;
}

}  // namespace

TEST(the_scene_is_copied_only_when_a_box_shows) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  Scene s;
  s.targets = r::create_targets(d, "test", kW, kH);
  s.uniforms =
      r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  s.layout = r::frame_layout(d);
  r::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  r::create_scene_copy(d, s.pipelines, s.copy, r::frame_layout(d, r::kFrameWater), "test.copy");
  CHECK(s.pipelines.finish(d));
  ge::gpu::end_load(d);
  s.frame = r::frame_group(d, s.layout, s.uniforms, s.sky);
  r::create_scene_copy_targets(d, s.copy, s.targets, "test.copy");
  s.rec.init(d, "test.timer", 4);
  s.copy.trust = 0;  // each frame by its own test
  create_own(d, s);

  // The eye at (100, 5, 100) looks along +z. Halves that a 16-bit float holds exactly.
  const r::ViewBox pool{{95, 0, 120}, {105, 2, 130}, 3};      // 20 m ahead
  const r::ViewBox corner{{110, 9, 119}, {111, 10, 120}, 3};  // a small one up in a corner
  const r::ViewBox behind{{95, 0, 60}, {105, 2, 70}, 3};
  CHECK(!copied(d, s, 0.5, 10, {pool}));  // the wall stands before it
  CHECK(copied(d, s, 0.25, 40, {pool}));
  CHECK(!copied(d, s, 0.5, 10, {pool, corner, behind}));  // the last frame's answer is not kept
  CHECK(copied(d, s, 0.75, 0, {pool}));                   // open sky behind it
  CHECK(!copied(d, s, 0.5, 40, {behind}));
  CHECK(copied(d, s, 0.125, 40, {behind, corner}));
  CHECK((s.drawn == std::vector<bool>{false, true}));  // a box's own draw goes by that box alone
  CHECK(!copied(d, s, 0.5, 10, {pool}));
  // A box whose readers are the surfaces inside it: the wall before it, behind it, in it; and the
  // eye in it changes nothing.
  const r::ViewBox lit{{0, -50, 120}, {200, 60, 130}, 3, true};
  CHECK(!copied(d, s, 0.25, 10, {lit}));
  CHECK(!copied(d, s, 0.25, 40, {lit}));
  CHECK(!copied(d, s, 0.25, 0, {lit}));
  CHECK(copied(d, s, 0.25, 25, {lit}));
  const r::ViewBox round{{0, -50, 90}, {200, 60, 130}, 3, true};
  CHECK(!copied(d, s, 0.5, 40, {round}));
  CHECK(copied(d, s, 0.75, 25, {round}));
  CHECK(!copied(d, s, 0.5, 10, {pool}));
  // A sea has no edge: it shows past a far wall, and not from behind a near one.
  const r::ViewBox sea{{-1e12, -60, -1e12}, {1e12, -50, 1e12}, 3};
  CHECK(!copied(d, s, 0.5, 10, {sea}));
  CHECK(copied(d, s, 0.25, 0, {sea}));
  CHECK(copied(d, s, 0.75, 1000, {sea}));
  CHECK(!copied(d, s, 0.5, 10, {pool}));
  // Outright: the eye beside a box, no box to test, asked for before or after the boxes.
  CHECK(copied(d, s, 1.5, 0.3, {{{100.2, 0, 90}, {110, 8, 110}}}));
  CHECK(copied(d, s, 1.25, 10, {}));
  CHECK(copied(d, s, 1.75, 10, {pool}, true));
  CHECK((s.drawn == std::vector<bool>{true}));  // nothing was tested: drawn as well
  CHECK(copied(d, s, 2.5, 10, {pool}, false, true));
  CHECK((s.drawn == std::vector<bool>{false}));  // the copy is asked for, the box still hidden

  // Once a box has shown it is taken to show for `trust` frames, then asked again.
  s.copy.trust = 3;
  CHECK(!copied(d, s, 0.5, 10, {pool}));
  CHECK(copied(d, s, 0.25, 40, {pool}));
  int outright = 0;
  for (int k = 0; k < 12; ++k) outright += copied(d, s, 2 + k / 8.0, 10, {pool}) ? 1 : 0;
  CHECK(outright == 3);
  CHECK(!copied(d, s, 0.75, 10, {pool}));

  // A frame with nothing to draw runs the pass once, on nothing; the next is idle.
  s.copy.answers->warm = false;
  for (int k = 0; k < 2; ++k) {
    s.rec.begin_frame(d);
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    r::warm_scene_copy(s.copy, s.pipelines, s.rec, e, s.targets, s.frame.water, "copy");
    s.rec.end_frame(e);
    wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    s.rec.after_submit(d);
    CHECK(s.rec.stats.count == 1);
    CHECK(s.copy.answers->warm);
  }
  CHECK(d.errors.load() == 0);
}
