// A point of a wall drawn under the living light and its light read back: a room's field on the
// GPU, a pipeline a point, by whichever of the light's groups.
//
// ge:summary Test helper: the living light's light at one point of a wall, as a number
// ge:keywords test relight wall fixture readback still_group guest-lamp
// ge:skill render testing
#pragma once

#include <iterator>
#include <utility>
#include <vector>

#include "bake/scene.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/post.hpp"
#include "render/relight.hpp"
#include "render/trace.hpp"
#include "tests/render_relight_wall.wgsl.hpp"

namespace ge::test {

namespace b = bake;
namespace r = render;

struct WallRoom {
  b::Scene scene;
  relight::Field field;
  gpu::PipelineSet pipelines;
  r::TraceScene trace;
  r::Relight relight;
  r::FrameRecorder rec;
  wgpu::Texture out;
};

inline bool make_wall_room(gpu::Device& d, WallRoom& w, b::Scene scene) {
  w.scene = std::move(scene);
  relight::Spec spec;
  spec.occlusion = 0;
  w.field = relight::build_field(w.scene, spec);
  r::create_trace_scene(d, w.trace, r::build_trace(w.scene.positions, w.scene.indices));
  r::create_relight(d, w.pipelines, w.relight, w.trace.layout);
  if (!w.pipelines.finish(d)) return false;
  gpu::end_load(d);
  r::set_relight_field(d, w.relight, w.field, w.scene.lights);
  w.rec.init(d, "relight-wall", 4);
  wgpu::TextureDescriptor td{};
  td.size = {1, 1, 1};
  td.format = wgpu::TextureFormat::RGBA32Float;
  td.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  w.out = d.device.CreateTexture(&td);
  return true;
}

// What draws the light at `at`, a point of a face of triangle `tri`'s plane that looks up.
inline wgpu::RenderPipeline wall_at(gpu::Device& d, const WallRoom& w, uint32_t tri,
                                    const float (&at)[3]) {
  const r::RelightSheet s = r::relight_sheet(w.field, tri);
  double cell[2] = {0, 0};
  for (int k = 0; k < 3; k++) {
    cell[0] += double{s.u[k]} * double{at[k]};
    cell[1] += double{s.v[k]} * double{at[k]};
  }
  const wgpu::ConstantEntry set[] = {
      {.key = "at_x", .value = double{at[0]}},     {.key = "at_y", .value = double{at[1]}},
      {.key = "at_z", .value = double{at[2]}},     {.key = "cell_x", .value = cell[0]},
      {.key = "cell_y", .value = cell[1]},         {.key = "box_x", .value = double(s.box[0])},
      {.key = "box_y", .value = double(s.box[1])}, {.key = "box_z", .value = double(s.box[2])},
      {.key = "box_w", .value = double(s.box[3])},
  };
  const wgpu::ShaderModule module =
      gpu::create_shader(d, wgsl::render_relight_wall, "relight-wall");
  const wgpu::BindGroupLayout none =
      r::make_layout(d, "relight-wall.none", {}, wgpu::ShaderStage::Fragment);
  wgpu::ColorTargetState colour{};
  colour.format = wgpu::TextureFormat::RGBA32Float;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_wall";
  fragment.constantCount = std::size(set);
  fragment.constants = set;
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor p{};
  p.label = "relight-wall.wall";
  p.layout = r::make_pipeline_layout(d, "relight-wall.wall", {none, none, none, w.relight.layout});
  p.vertex.module = module;
  p.vertex.entryPoint = "vs_wall";
  p.fragment = &fragment;
  return d.device.CreateRenderPipeline(&p);
}

// The light `wall` draws after `frames` frames with these guests, by `group` or the still one.
inline double wall_light(gpu::Device& d, WallRoom& w, const wgpu::RenderPipeline& wall,
                         const std::vector<b::Light>& guests, bool still, int frames) {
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
    pass.SetPipeline(wall);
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
  gpu::wait(d, back.MapAsync(wgpu::MapMode::Read, 0, bd.size, wgpu::CallbackMode::WaitAnyOnly,
                             [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                               mapped = s == wgpu::MapAsyncStatus::Success;
                             }));
  if (!mapped) return -1;
  return double{static_cast<const float*>(back.GetConstMappedRange(0, bd.size))[0]};
}

}  // namespace ge::test
