// The gas globes' ring, its upload and its pipeline.
//
// ge:summary The gas globes' ring and pipeline: a blast under water kept once, drawn off the clock
// ge:keywords render explosion underwater gas globe ring upload pipeline create_globes add_globe
// ge:skill render
// ge:test tests/render_gas_globe_test.cpp
#include "render/gas_globe.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/size.hpp"
#include "render/gas_globe.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

struct GpuClock {
  float now, pixel, pad[2];
};

constexpr uint32_t kGlobeVerts = 6 * (1 + 11);    // gas_globe.wgsl's card and its kBubbles
constexpr double kSecond = 0.62, kCrushed = 0.3;  // gas_globe.wgsl's
constexpr double kEpochS = 900;  // the clock starts again past this: a float keeps its grain
constexpr double kHalfTurn = 3.141592653589793;

}  // namespace

double globe_radius(double age) {
  if (age < 0) return 0;
  if (age < kGlobeBeatS[0]) {
    const double s = core::libm::sin(kHalfTurn * age / kGlobeBeatS[0]);
    return std::max(std::sqrt(std::max(s, 0.0)), age > 0.5 * kGlobeBeatS[0] ? kCrushed : 0.0);
  }
  const double x = (age - kGlobeBeatS[0]) / kGlobeBeatS[1];
  if (x >= 1) return 0;
  return kCrushed + (kSecond - kCrushed) * std::sqrt(core::libm::sin(kHalfTurn * std::min(x, 0.5)));
}

void create_globes(gpu::Device& device, gpu::PipelineSet& pipelines, GasGlobes& gs,
                   const wgpu::BindGroupLayout& frame) {
  gs.params = make_buffer(device, "globes.clock", sizeof(GpuClock), BU::Uniform | BU::CopyDst);
  gs.list = make_buffer(device, "globes.ring", sizeof gs.ring, BU::Storage | BU::CopyDst);
  gs.layout = make_layout(device, "globes", {Slot::uniform, Slot::storage_read},
                          wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule m = gpu::create_shader(device, wgsl::gas_globe, "globes");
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
  fragment.entryPoint = "fs_globe";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Greater;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "globes";
  desc.layout = make_pipeline_layout(device, "globes", {frame, gs.layout});
  desc.vertex.module = m;
  desc.vertex.entryPoint = "vs_globe";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  gs.p_draw = pipelines.add_render(device, desc);
}

void bind_globe_targets(gpu::Device& device, GasGlobes& gs, const FrameTargets& targets) {
  gs.height = targets.height;
  gs.group = make_group(device, "globes", gs.layout, {gs.params, gs.list});
}

void add_globe(GasGlobes& gs, const GasGlobe& globe) {
  if (gs.added == 0) gs.epoch = globe.born_s;
  GpuGlobe& g = gs.ring[core::to_size(gs.added % kMaxGlobes)];
  g = GpuGlobe{};
  for (int k = 0; k < 3; ++k) {
    g.at[k] = static_cast<float>(globe.at[k]);
    g.light[k] = globe.light[k];
    g.tint[k] = globe.tint[k];
  }
  g.born = static_cast<float>(globe.born_s - gs.epoch);
  g.radius = static_cast<float>(globe.radius_m);
  g.surface_y = static_cast<float>(std::min(globe.surface_y, 1e6));
  g.seed = globe.seed;
  ++gs.added;
}

void clear_globes(GasGlobes& gs) { gs.added = gs.sent = gs.from = 0; }

void prepare_globes(gpu::Device& device, GasGlobes& gs, const FrameView& view) {
  const uint32_t cap = kMaxGlobes;
  gs.from = std::max(gs.from, gs.added > cap ? gs.added - cap : 0);
  if (gs.from >= gs.added) return;
  if (view.time_s - gs.epoch > kEpochS) {
    const auto by = static_cast<float>(view.time_s - gs.epoch);
    for (GpuGlobe& g : gs.ring) g.born -= by;
    gs.epoch = view.time_s;
    gs.sent = gs.from;
  }
  const auto now = static_cast<float>(view.time_s - gs.epoch);
  gs.sent = std::max(gs.sent, gs.from);
  while (gs.sent < gs.added) {
    const uint64_t first = gs.sent % cap;
    const uint64_t n = std::min<uint64_t>(gs.added - gs.sent, cap - first);
    device.queue.WriteBuffer(gs.list, first * sizeof(GpuGlobe), &gs.ring[core::to_size(first)],
                             core::to_size(n * sizeof(GpuGlobe)));
    gs.sent += n;
  }
  while (gs.from < gs.added) {
    const GpuGlobe& g = gs.ring[core::to_size(gs.from % cap)];
    if (now - g.born < static_cast<float>(kGlobeLife)) break;
    ++gs.from;
  }
  GpuClock k{};
  k.now = now;
  k.pixel = static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(gs.height, 1u));
  device.queue.WriteBuffer(gs.params, 0, &k, sizeof k);
}

void draw_globes(const GasGlobes& gs, const gpu::PipelineSet& pipelines, OverPass& over,
                 const wgpu::BindGroup& frame) {
  if (gs.from >= gs.added) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetPipeline(pipelines.render(gs.p_draw));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, gs.group);
  const uint32_t cap = kMaxGlobes;
  for (uint64_t at = gs.from; at < gs.added;) {
    const auto first = static_cast<uint32_t>(at % cap);
    const auto n = static_cast<uint32_t>(std::min<uint64_t>(gs.added - at, cap - first));
    pass.Draw(kGlobeVerts, n, 0, first);
    ++over.rec.current().draws;
    at += n;
  }
}

}  // namespace ge::render
