// The spent cases' ring, its upload and its pipeline.
//
// ge:summary The spent cases' ring and pipeline: add a solved flight, upload it once, draw
// ge:keywords render casings ring upload pipeline create_casings add_casing
// ge:skill render
// ge:test tests/render_casing_test.cpp
#include "render/casings.hpp"

#include <algorithm>
#include <cmath>

#include "core/size.hpp"
#include "render/casings.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

struct GpuClock {
  float now, pixel, pad[2];
};

constexpr uint32_t kSides = 12, kStrips = 9;  // casings.wgsl's
constexpr uint32_t kCaseVerts = 6 * (1 + kSides * kStrips);
constexpr double kEpochS = 900;  // the clock starts again past this: a float keeps its grain

}  // namespace

void create_casings(gpu::Device& device, gpu::PipelineSet& pipelines, Casings& c,
                    const wgpu::BindGroupLayout& frame, const CasingSettings& settings) {
  c.settings = settings;
  c.settings.capacity = std::max(settings.capacity, 1u);
  c.ring.assign(c.settings.capacity, GpuCasing{});
  c.params = make_buffer(device, "casings.clock", sizeof(GpuClock), BU::Uniform | BU::CopyDst);
  c.list = make_buffer(device, "casings.ring", uint64_t{c.settings.capacity} * sizeof(GpuCasing),
                       BU::Storage | BU::CopyDst);
  c.layout = make_layout(device, "casings", {Slot::uniform, Slot::storage_read},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule m = gpu::create_shader(device, wgsl::casings, "casings");
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::BlendState most{};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[0].blend = &over;
  colours[1].format = kMotionFormat;
  colours[1].blend = &most;
  colours[1].writeMask = wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = m;
  fragment.entryPoint = "fs_case";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Greater;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "casings";
  desc.layout = make_pipeline_layout(device, "casings", {frame, c.layout});
  desc.vertex.module = m;
  desc.vertex.entryPoint = "vs_case";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  // A round body without its far side needs no depth of its own.
  desc.primitive.cullMode = wgpu::CullMode::Back;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  c.p_draw = pipelines.add_render(device, desc);
}

void bind_casing_targets(gpu::Device& device, Casings& c, const FrameTargets& targets) {
  c.height = targets.height;
  c.group = make_group(device, "casings", c.layout, {c.params, c.list});
}

CasingFlight add_casing(Casings& c, const CasingThrow& t, CasingTrace trace, void* world) {
  if (c.added == 0) c.epoch = t.born_s;
  CasingFlight f = fly_casing(t, trace, world, c.epoch);
  c.ring[core::to_size(c.added % c.settings.capacity)] = f.record;
  ++c.added;
  return f;
}

void keep_casing(Casings& c, const CasingFlight& f, double born_s) {
  if (c.added == 0) c.epoch = born_s;
  GpuCasing& g = c.ring[core::to_size(c.added % c.settings.capacity)];
  g = f.record;
  g.born = static_cast<float>(born_s - c.epoch);
  ++c.added;
}

void clear_casings(Casings& c) { c.added = c.sent = c.from = 0; }

void prepare_casings(gpu::Device& device, Casings& c, const FrameView& view) {
  const uint32_t cap = c.settings.capacity;
  c.from = std::max(c.from, c.added > cap ? c.added - cap : 0);
  if (c.from >= c.added) return;
  if (view.time_s - c.epoch > kEpochS) {
    const auto by = static_cast<float>(view.time_s - c.epoch);
    for (GpuCasing& g : c.ring) g.born -= by;
    c.epoch = view.time_s;
    c.sent = c.from;
  }
  const auto now = static_cast<float>(view.time_s - c.epoch);
  c.sent = std::max(c.sent, c.from);
  while (c.sent < c.added) {
    const uint64_t first = c.sent % cap;
    const uint64_t n = std::min<uint64_t>(c.added - c.sent, cap - first);
    device.queue.WriteBuffer(c.list, first * sizeof(GpuCasing), &c.ring[core::to_size(first)],
                             core::to_size(n * sizeof(GpuCasing)));
    c.sent += n;
  }
  while (c.from < c.added) {
    const GpuCasing& g = c.ring[core::to_size(c.from % cap)];
    if (now - g.born < g.over) break;
    ++c.from;
  }
  GpuClock k{};
  k.now = now;
  k.pixel = static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(c.height, 1u));
  device.queue.WriteBuffer(c.params, 0, &k, sizeof k);
}

void draw_casings(const Casings& c, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame) {
  if (c.from >= c.added) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetPipeline(pipelines.render(c.p_draw));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, c.group);
  const uint32_t cap = c.settings.capacity;
  for (uint64_t at = c.from; at < c.added;) {
    const auto first = static_cast<uint32_t>(at % cap);
    const auto n = static_cast<uint32_t>(std::min<uint64_t>(c.added - at, cap - first));
    pass.Draw(kCaseVerts, n, 0, first);
    ++over.rec.current().draws;
    at += n;
  }
}

}  // namespace ge::render
