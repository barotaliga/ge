// The scene's copies: their textures, the boxes' test and the copy dispatched from what it found.
//
// ge:summary The scene copied for a liquid: the boxes' test against the depth, the indirect copy
// ge:keywords render scene-copy occlusion indirect-dispatch pipelines passes
// ge:skill render water
// ge:test tests/render_scene_copy_test.cpp
#include "render/scene_copy.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "render/scene_copy.wgsl.hpp"

namespace ge::render {
namespace {

constexpr uint32_t kGroup = 8;  // scene_copy.wgsl's workgroup side
// m: an eye this near a box may have its nearest face cut by the near plane.
constexpr double kNearEye = 0.5;
// A box is drawn no further from the eye than this, m: past any horizon. A sea's box has no end
// (1e12 m), and a triangle with corners out there is lost in some rasterizers' 32-bit clipping (an
// Apple GPU counted no pixel of it), so the sea would show with no copy under it.
constexpr double kBoxReach = 1e5;

bool beside(const ViewBox& b, const double eye[3]) {
  for (int a = 0; a < 3; ++a)
    if (eye[a] < b.lo[a] - kNearEye || eye[a] > b.hi[a] + kNearEye) return false;
  return true;
}

}  // namespace

void create_scene_copy(gpu::Device& device, gpu::PipelineSet& pipelines, SceneCopy& copy,
                       const wgpu::BindGroupLayout& frame, std::string_view label) {
  copy.shows_layout = make_layout(device, label, {Slot::storage_read, Slot::depth},
                                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  copy.decide_layout =
      make_layout(device, label, {Slot::storage_read, Slot::storage, Slot::storage},
                  wgpu::ShaderStage::Compute);
  copy.copy_layout =
      make_layout(device, label, {Slot::texture, Slot::depth, Slot::store_2d, Slot::store_r32},
                  wgpu::ShaderStage::Compute);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::scene_copy, label);
  {
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_ground";
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    // The near faces, by the depth test alone: the winding is the lava's air's, whose back-face
    // cull keeps the far ones.
    depth.depthCompare = wgpu::CompareFunction::Greater;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = wgpu::StringView(label.data(), label.size());
    desc.layout = make_pipeline_layout(device, label, {frame, copy.shows_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_shows";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::Front;
    desc.depthStencil = &depth;
    copy.p_shows = pipelines.add_render(device, desc);
    depth.depthCompare = wgpu::CompareFunction::Always;  // fs_ground asks the depth itself
    desc.primitive.cullMode = wgpu::CullMode::Back;
    desc.fragment = &fragment;
    copy.p_ground = pipelines.add_render(device, desc);
  }
  {
    wgpu::ComputePipelineDescriptor desc{};
    desc.label = wgpu::StringView(label.data(), label.size());
    desc.layout = make_pipeline_layout(device, label, {copy.copy_layout});
    desc.compute.module = module;
    desc.compute.entryPoint = "cs_copy";
    copy.p_copy = pipelines.add_compute(device, desc);
    desc.layout = make_pipeline_layout(device, label, {copy.decide_layout});
    desc.compute.entryPoint = "cs_decide";
    copy.p_decide = pipelines.add_compute(device, desc);
  }
  copy.boxes = make_buffer(device, label, size_t{kSceneCopyBoxes} * 32, wgpu::BufferUsage::Storage);
  copy.draws = make_buffer(device, label, size_t{kSceneCopyBoxes} * 16,
                           wgpu::BufferUsage::Storage | wgpu::BufferUsage::Indirect);
  copy.wanted = make_buffer(
      device, label, 20,
      wgpu::BufferUsage::Storage | wgpu::BufferUsage::Indirect | wgpu::BufferUsage::CopySrc);
  copy.answers = std::make_shared<SceneCopy::Answers>();
  for (auto& slot : copy.answers->slots)
    slot.buffer =
        make_buffer(device, label, 4, wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst);
  copy.passed = make_buffer(device, label, size_t{kSceneCopyBoxes} * 8,
                            wgpu::BufferUsage::Storage | wgpu::BufferUsage::QueryResolve);
  copy.decide_group =
      make_group(device, label, copy.decide_layout, {copy.passed, copy.wanted, copy.draws});
  wgpu::QuerySetDescriptor qd{};
  qd.label = wgpu::StringView(label.data(), label.size());
  qd.type = wgpu::QueryType::Occlusion;
  qd.count = kSceneCopyBoxes;
  copy.queries = device.device.CreateQuerySet(&qd);
}

void create_scene_copy_targets(gpu::Device& device, SceneCopy& copy, const FrameTargets& targets,
                               std::string_view label) {
  // CopySrc: a test reads them back.
  const auto usage = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding |
                     wgpu::TextureUsage::CopySrc;
  copy.colour = make_texture(device, label, targets.width, targets.height, 1, kHdrFormat, usage);
  copy.depth = make_texture(device, label, targets.width, targets.height, 1,
                            wgpu::TextureFormat::R32Float, usage);
  copy.colour_view = copy.colour.CreateView();
  copy.depth_view = copy.depth.CreateView();
  copy.shows_group = make_group(device, label, copy.shows_layout, {copy.boxes, targets.depth_view});
  copy.copy_group =
      make_group(device, label, copy.copy_layout,
                 {targets.hdr_view, targets.depth_view, copy.colour_view, copy.depth_view});
  copy.groups[0] = (targets.width + kGroup - 1) / kGroup;
  copy.groups[1] = (targets.height + kGroup - 1) / kGroup;
  copy.count = 0;  // the copy outright until a frame is staged
}

namespace {

// The answers that have come back: whether one of them says that a box showed.
bool answered_shown(gpu::Device& device, SceneCopy& copy) {
  using Slot = SceneCopy::Answers::Slot;
  bool shown = false, waiting = false;
  for (Slot& slot : copy.answers->slots) {
    if (slot.state == Slot::copied) {  // its frame has been submitted by now
      slot.state = Slot::mapping;
      slot.buffer.MapAsync(wgpu::MapMode::Read, 0, 4, wgpu::CallbackMode::AllowProcessEvents,
                           [keep = copy.answers, &slot](wgpu::MapAsyncStatus s, wgpu::StringView) {
                             slot.state =
                                 s == wgpu::MapAsyncStatus::Success ? Slot::ready : Slot::failed;
                           });
    }
    waiting = waiting || slot.state == Slot::mapping;
  }
  if (waiting) device.instance.ProcessEvents();
  for (Slot& slot : copy.answers->slots) {
    if (slot.state == Slot::ready) {
      const auto* x = static_cast<const uint32_t*>(slot.buffer.GetConstMappedRange(0, 4));
      shown = shown || (x && *x > 0);
      slot.buffer.Unmap();
      slot.state = Slot::empty;
    } else if (slot.state == Slot::failed) {
      slot.state = Slot::empty;
    }
  }
  return shown;
}

}  // namespace

void stage_scene_copy(gpu::Device& device, SceneCopy& copy, std::span<const ViewBox> boxes,
                      const double eye[3], bool always) {
  always = always || boxes.size() > kSceneCopyBoxes ||
           std::any_of(boxes.begin(), boxes.end(),
                       [&](const ViewBox& b) { return !b.ground && beside(b, eye); });
  if (answered_shown(device, copy)) copy.trusted = copy.trust;
  if (copy.trusted > 0) {
    --copy.trusted;
    always = true;
  }
  copy.count = always ? 0 : static_cast<uint32_t>(boxes.size());
  if (copy.count == 0) return;
  copy.ground.clear();
  std::vector<std::array<float, 8>> data;
  std::vector<std::array<uint32_t, 4>> draws;
  data.reserve(boxes.size());
  draws.reserve(boxes.size());
  for (const ViewBox& b : boxes) {
    copy.ground.push_back(b.ground);
    draws.push_back({b.vertices, 0, 0, 0});
    std::array<float, 8> box{};  // the low corner, a 0, the high corner, a 0
    for (size_t a = 0; a < 3; ++a) {
      const double from = eye[a] - kBoxReach, to = eye[a] + kBoxReach;
      box[a] = static_cast<float>(std::clamp(b.lo[a], from, to));
      box[a + 4] = static_cast<float>(std::clamp(b.hi[a], from, to));
    }
    data.push_back(box);
  }
  device.queue.WriteBuffer(copy.draws, 0, draws.data(), draws.size() * sizeof draws[0]);
  device.queue.WriteBuffer(copy.boxes, 0, data.data(), data.size() * sizeof data[0]);
  const uint32_t wanted[5] = {0, copy.groups[1], 1, copy.groups[0], copy.count};
  device.queue.WriteBuffer(copy.wanted, 0, wanted, sizeof wanted);
}

void encode_scene_copy(const SceneCopy& copy, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                       const wgpu::BindGroup& frame, std::string_view name, bool always) {
  const bool tested = copy.count > 0;
  const int parts = tested ? 2 : 1;
  if (tested) {
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = targets.depth_view;
    depth.depthReadOnly = true;
    wgpu::RenderPassDescriptor desc{};
    desc.depthStencilAttachment = &depth;
    desc.occlusionQuerySet = copy.queries;
    wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, name, 0, parts);
    pass.SetBindGroup(0, frame);
    pass.SetBindGroup(1, copy.shows_group);
    for (const bool ground : {false, true}) {
      pass.SetPipeline(pipelines.render(ground ? copy.p_ground : copy.p_shows));
      for (uint32_t i = 0; i < copy.count; ++i) {
        if (copy.ground[i] != ground) continue;
        pass.BeginOcclusionQuery(i);
        pass.Draw(36, 1, 0, i);
        pass.EndOcclusionQuery();
        ++rec.current().draws;
      }
    }
    pass.End();
    encoder.ResolveQuerySet(copy.queries, 0, copy.count, copy.passed, 0);
  }
  wgpu::ComputePassEncoder pass = rec.compute_part(encoder, name, parts - 1, parts);
  if (tested) {
    pass.SetPipeline(pipelines.compute(copy.p_decide));
    pass.SetBindGroup(0, copy.decide_group);
    pass.DispatchWorkgroups(1);
    ++rec.current().dispatches;
  }
  pass.SetPipeline(pipelines.compute(copy.p_copy));
  pass.SetBindGroup(0, copy.copy_group);
  if (tested && !always)
    pass.DispatchWorkgroupsIndirect(copy.wanted, 0);
  else
    pass.DispatchWorkgroups(copy.groups[0], copy.groups[1]);
  ++rec.current().dispatches;
  pass.End();
  if (!tested) return;
  copy.answers->warm = true;
  if (copy.trust == 0) return;
  for (auto& slot : copy.answers->slots) {
    if (slot.state != SceneCopy::Answers::Slot::empty) continue;
    encoder.CopyBufferToBuffer(copy.wanted, 0, slot.buffer, 0, 4);
    slot.state = SceneCopy::Answers::Slot::copied;
    break;
  }
}

void warm_scene_copy(const SceneCopy& copy, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                     const wgpu::BindGroup& frame, std::string_view name) {
  if (copy.answers->warm) {
    rec.idle(encoder, name);
    return;
  }
  // The buffers are as they were made, all zero: two boxes of no size, no group, no instance.
  copy.answers->warm = true;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthReadOnly = true;
  wgpu::RenderPassDescriptor desc{};
  desc.depthStencilAttachment = &depth;
  desc.occlusionQuerySet = copy.queries;
  wgpu::RenderPassEncoder boxes = rec.render_part(encoder, desc, name, 0, 2);
  boxes.SetBindGroup(0, frame);
  boxes.SetBindGroup(1, copy.shows_group);
  uint32_t query = 0;
  for (const uint32_t p : {copy.p_shows, copy.p_ground}) {
    boxes.SetPipeline(pipelines.render(p));
    boxes.BeginOcclusionQuery(query++);
    boxes.Draw(36);
    boxes.EndOcclusionQuery();
  }
  boxes.DrawIndirect(copy.draws, 0);
  boxes.End();
  encoder.ResolveQuerySet(copy.queries, 0, query, copy.passed, 0);
  wgpu::ComputePassEncoder pass = rec.compute_part(encoder, name, 1, 2);
  pass.SetPipeline(pipelines.compute(copy.p_decide));
  pass.SetBindGroup(0, copy.decide_group);
  pass.DispatchWorkgroups(1);
  pass.SetPipeline(pipelines.compute(copy.p_copy));
  pass.SetBindGroup(0, copy.copy_group);
  pass.DispatchWorkgroupsIndirect(copy.wanted, 0);
  pass.End();
}

void draw_shown(const SceneCopy& copy, wgpu::RenderPassEncoder& pass, FrameRecorder& rec,
                size_t box, uint32_t vertices) {
  if (box < copy.count)
    pass.DrawIndirect(copy.draws, box * 16);
  else
    pass.Draw(vertices);  // nothing was tested: the copy was made outright
  ++rec.current().draws;
}

}  // namespace ge::render
