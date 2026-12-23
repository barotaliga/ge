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

bool beside(const ViewBox& b, const double eye[3]) {
  for (int a = 0; a < 3; ++a)
    if (eye[a] < b.lo[a] - kNearEye || eye[a] > b.hi[a] + kNearEye) return false;
  return true;
}

}  // namespace

void create_scene_copy(gpu::Device& device, gpu::PipelineSet& pipelines, SceneCopy& copy,
                       const wgpu::BindGroupLayout& frame, std::string_view label) {
  copy.shows_layout =
      make_layout(device, label, {Slot::storage_read, Slot::storage, Slot::depth, Slot::storage},
                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  copy.copy_layout =
      make_layout(device, label, {Slot::texture, Slot::depth, Slot::store_2d, Slot::store_r32},
                  wgpu::ShaderStage::Compute);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::scene_copy, label);
  {
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_shows";
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = wgpu::StringView(label.data(), label.size());
    desc.layout = make_pipeline_layout(device, label, {frame, copy.shows_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_shows";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    copy.p_shows = pipelines.add_render(device, desc);
  }
  {
    wgpu::ComputePipelineDescriptor desc{};
    desc.label = wgpu::StringView(label.data(), label.size());
    desc.layout = make_pipeline_layout(device, label, {copy.copy_layout});
    desc.compute.module = module;
    desc.compute.entryPoint = "cs_copy";
    copy.p_copy = pipelines.add_compute(device, desc);
  }
  copy.boxes = make_buffer(device, label, size_t{kSceneCopyBoxes} * 32, wgpu::BufferUsage::Storage);
  copy.draws = make_buffer(device, label, size_t{kSceneCopyBoxes} * 16,
                           wgpu::BufferUsage::Storage | wgpu::BufferUsage::Indirect);
  copy.wanted =
      make_buffer(device, label, 16, wgpu::BufferUsage::Storage | wgpu::BufferUsage::Indirect);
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
  copy.shows_group = make_group(device, label, copy.shows_layout,
                                {copy.boxes, copy.wanted, targets.depth_view, copy.draws});
  copy.copy_group =
      make_group(device, label, copy.copy_layout,
                 {targets.hdr_view, targets.depth_view, copy.colour_view, copy.depth_view});
  copy.groups[0] = (targets.width + kGroup - 1) / kGroup;
  copy.groups[1] = (targets.height + kGroup - 1) / kGroup;
  copy.count = 0;  // the copy outright until a frame is staged
}

void stage_scene_copy(gpu::Device& device, SceneCopy& copy, std::span<const ViewBox> boxes,
                      const double eye[3], bool always) {
  always = always || boxes.size() > kSceneCopyBoxes ||
           std::any_of(boxes.begin(), boxes.end(),
                       [&](const ViewBox& b) { return !b.ground && beside(b, eye); });
  copy.count = always ? 0 : static_cast<uint32_t>(boxes.size());
  if (copy.count == 0) return;
  std::vector<std::array<float, 8>> data;
  std::vector<std::array<uint32_t, 4>> draws;
  data.reserve(boxes.size());
  draws.reserve(boxes.size());
  for (const ViewBox& b : boxes) {
    draws.push_back({b.vertices, 0, 0, 0});
    data.push_back({static_cast<float>(b.lo[0]), static_cast<float>(b.lo[1]),
                    static_cast<float>(b.lo[2]), b.ground ? 1.0f : 0.0f,
                    static_cast<float>(b.hi[0]), static_cast<float>(b.hi[1]),
                    static_cast<float>(b.hi[2]), 0});
  }
  device.queue.WriteBuffer(copy.draws, 0, draws.data(), draws.size() * sizeof draws[0]);
  device.queue.WriteBuffer(copy.boxes, 0, data.data(), data.size() * sizeof data[0]);
  const uint32_t wanted[4] = {0, copy.groups[1], 1, copy.groups[0]};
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
    wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, name, 0, parts);
    pass.SetPipeline(pipelines.render(copy.p_shows));
    pass.SetBindGroup(0, frame);
    pass.SetBindGroup(1, copy.shows_group);
    pass.Draw(36, copy.count);
    ++rec.current().draws;
    pass.End();
  }
  wgpu::ComputePassEncoder pass = rec.compute_part(encoder, name, parts - 1, parts);
  pass.SetPipeline(pipelines.compute(copy.p_copy));
  pass.SetBindGroup(0, copy.copy_group);
  if (tested && !always)
    pass.DispatchWorkgroupsIndirect(copy.wanted, 0);
  else
    pass.DispatchWorkgroups(copy.groups[0], copy.groups[1]);
  ++rec.current().dispatches;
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
