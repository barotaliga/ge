// engine/render/relight's still view: a floor with a guest over it is brighter by `group` than by
// `still_group`, by which it is just as it is with no guest and none of the guest's bounce; and
// nothing is written for it unless it is asked for.
//
// ge:summary Tests the living light's still view: a guest's light is in the one group alone
// ge:keywords test render relight still_view still_group guest-lamp world-only mirror
// ge:skill render testing
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "relight_two_rooms.hpp"
#include "render/post.hpp"
#include "render/relight.hpp"
#include "render/trace.hpp"
#include "tests/render_relight_wall.wgsl.hpp"

namespace {

namespace b = ge::bake;
namespace r = ge::render;

constexpr float kAt[3] = {-2.6f, 0, -0.4f};  // on the lit room's floor, the scene's first face

struct Room {
  b::Scene scene = ge::test::two_rooms(false);
  ge::relight::Field field;
  ge::gpu::PipelineSet pipelines;
  r::TraceScene trace;
  r::Relight relight;
  r::FrameRecorder rec;
  wgpu::RenderPipeline wall;
  wgpu::Texture out;
};

bool make(ge::gpu::Device& d, Room& w) {
  ge::relight::Spec spec;
  spec.occlusion = 0;
  w.field = ge::relight::build_field(w.scene, spec);
  r::create_trace_scene(d, w.trace, r::build_trace(w.scene.positions, w.scene.indices));
  r::create_relight(d, w.pipelines, w.relight, w.trace.layout);
  if (!w.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  r::set_relight_field(d, w.relight, w.field, w.scene.lights);
  w.rec.init(d, "relight-still-test", 4);

  const r::RelightSheet s = r::relight_sheet(w.field, 0);
  double cell[2] = {0, 0};
  for (int k = 0; k < 3; k++) {
    cell[0] += double{s.u[k]} * double{kAt[k]};
    cell[1] += double{s.v[k]} * double{kAt[k]};
  }
  const wgpu::ConstantEntry at[] = {
      {.key = "at_x", .value = double{kAt[0]}},    {.key = "at_y", .value = double{kAt[1]}},
      {.key = "at_z", .value = double{kAt[2]}},    {.key = "cell_x", .value = cell[0]},
      {.key = "cell_y", .value = cell[1]},         {.key = "box_x", .value = double(s.box[0])},
      {.key = "box_y", .value = double(s.box[1])}, {.key = "box_z", .value = double(s.box[2])},
      {.key = "box_w", .value = double(s.box[3])},
  };
  const wgpu::ShaderModule module =
      ge::gpu::create_shader(d, ge::wgsl::render_relight_wall, "relight-still-test");
  const wgpu::BindGroupLayout none =
      r::make_layout(d, "relight-still-test.none", {}, wgpu::ShaderStage::Fragment);
  wgpu::ColorTargetState colour{};
  colour.format = wgpu::TextureFormat::RGBA32Float;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_wall";
  fragment.constantCount = std::size(at);
  fragment.constants = at;
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor p{};
  p.label = "relight-still-test.wall";
  p.layout =
      r::make_pipeline_layout(d, "relight-still-test.wall", {none, none, none, w.relight.layout});
  p.vertex.module = module;
  p.vertex.entryPoint = "vs_wall";
  p.fragment = &fragment;
  w.wall = d.device.CreateRenderPipeline(&p);
  wgpu::TextureDescriptor td{};
  td.size = {1, 1, 1};
  td.format = colour.format;
  td.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  w.out = d.device.CreateTexture(&td);
  return true;
}

// The floor's light at kAt after `frames` frames with these guests, by `group` or the still one.
double lit(ge::gpu::Device& d, Room& w, const std::vector<b::Light>& guests, bool still,
           int frames) {
  wgpu::BufferDescriptor bd{};
  bd.size = 256;
  bd.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
  const wgpu::Buffer back = d.device.CreateBuffer(&bd);
  for (int f = 0; f < frames; f++) {
    w.rec.begin_frame(d);
    r::prepare_relight(d, w.relight, guests, {});
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    r::encode_relight(w.relight, w.pipelines, w.trace, w.rec, e);
    wgpu::RenderPassColorAttachment to{};
    to.view = w.out.CreateView();
    to.loadOp = wgpu::LoadOp::Clear;
    to.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &to;
    wgpu::RenderPassEncoder pass = e.BeginRenderPass(&desc);
    pass.SetPipeline(w.wall);
    pass.SetBindGroup(3, still ? w.relight.still_group : w.relight.group);
    pass.Draw(3);
    pass.End();
    wgpu::TexelCopyTextureInfo from{};
    from.texture = w.out;
    wgpu::TexelCopyBufferInfo into{};
    into.buffer = back;
    into.layout.bytesPerRow = 256;
    into.layout.rowsPerImage = 1;
    const wgpu::Extent3D one{1, 1, 1};
    e.CopyTextureToBuffer(&from, &into, &one);
    w.rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    w.rec.after_submit(d);
  }
  bool mapped = false;
  ge::gpu::wait(d, back.MapAsync(wgpu::MapMode::Read, 0, bd.size, wgpu::CallbackMode::WaitAnyOnly,
                                 [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                                   mapped = s == wgpu::MapAsyncStatus::Success;
                                 }));
  if (!mapped) return -1;
  return double{static_cast<const float*>(back.GetConstMappedRange(0, bd.size))[0]};
}

}  // namespace

TEST(the_still_view_has_none_of_a_guests_light) {
  auto d = ge::test::test_device();
  if (!d) return;
  Room w;
  CHECK(make(*d, w));
  const double bare = lit(*d, w, {}, false, 1);
  b::Light rocket;
  rocket.pos[0] = -2.4, rocket.pos[1] = 0.7, rocket.pos[2] = -0.4;
  for (double& c : rocket.colour) c = 5;
  rocket.radius = 0.05;
  rocket.core = 0.3;
  rocket.reach = 6;

  // Not asked for, nothing is kept up for it.
  lit(*d, w, {rocket}, false, 1);
  CHECK(w.relight.staged_still.empty());

  w.relight.settings.still_view = true;
  const double live = lit(*d, w, {rocket}, false, 8), still = lit(*d, w, {rocket}, true, 1);
  CHECK_MSG(bare > 0.01, "with no guest the floor holds " + std::to_string(bare));
  CHECK_MSG(live > bare * 1.5, "with one it holds " + std::to_string(live));
  CHECK_MSG(
      std::fabs(still - bare) <= bare * 1e-5,
      "by the still group it holds " + std::to_string(still) + " for " + std::to_string(bare));
  // Its bounce, which runs on a while after it has gone, is not there either.
  const double after = lit(*d, w, {}, true, 1);
  CHECK_MSG(std::fabs(after - bare) <= bare * 1e-5, "after it " + std::to_string(after));
  CHECK(d->errors.load() == 0u);
}
