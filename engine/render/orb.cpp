// The energy balls' looks, their staging and their one pipeline.
//
// ge:summary The energy balls' looks, staging from the eye, the pipeline and the draw
// ge:keywords render orb orbs looks stage_orbs pipeline plasma blaster cannon spit
// ge:skill render
// ge:test tests/render_orb_test.cpp
#include "render/orb.hpp"

#include <algorithm>
#include <cmath>

#include "render/orbs.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr int kMaxLooks = 8;

constexpr OrbLook kLooks[] = {
    {.id = "orb.plasma"},
    {.id = "orb.bolt",
     .radius_m = 0.06f,
     .long_by = 6,
     .heart = 0.26f,
     .heart_keys = 4,
     .body_keys = 3.4f,
     .rgb = {1.0f, 0.3f, 0.02f},
     .veins = 0.35f,
     .vein_scale = 0.8f,
     .turns_hz = 4,
     .corona = 0.15f,
     .grow_s = 0.02f},
    {.id = "orb.cannon",
     .radius_m = 0.42f,
     .heart = 0.28f,
     .heart_keys = 8,
     .body_keys = 1.7f,
     .rgb = {0.03f, 0.9f, 0.08f},
     .veins = 0.95f,
     .vein_scale = 1.5f,
     .turns_hz = 0.7f,
     .corona = 1.0f,
     .grow_s = 0.09f},
    {.id = "orb.spit",
     .radius_m = 0.1f,
     .long_by = 2,
     .heart = 0.3f,
     .heart_keys = 2,
     .body_keys = 1.2f,
     .rgb = {0.3f, 0.75f, 0.03f},
     .veins = 0.5f,
     .vein_scale = 1.0f,
     .turns_hz = 2,
     .corona = 0.0f},
    {.id = "orb.fire",
     .radius_m = 0.11f,
     .long_by = 3.2f,
     .heart = 0.3f,
     .heart_keys = 4,
     .heart_rgb = {1.0f, 0.78f, 0.28f},
     .body_keys = 1.7f,
     .rgb = {1.0f, 0.3f, 0.015f},
     .veins = 0.9f,
     .vein_scale = 1.6f,
     .turns_hz = 5,
     .corona = 0.12f,
     .grow_s = 0.05f},
};
static_assert(std::size(kLooks) <= kMaxLooks);

// orbs.wgsl's Look, a vec4 a row.
struct GpuLook {
  float radius, long_by, heart, corona;
  float rgb[3], veins;
  float heart_keys, body_keys, vein_scale, turns;
  float grow, heart_rgb[3];
};
struct GpuParams {
  float pixel, pad[3];
  GpuLook looks[kMaxLooks];
};

}  // namespace

std::span<const OrbLook> orb_looks() { return kLooks; }

const OrbLook* orb_look(std::string_view id) {
  for (const OrbLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

void create_orbs(gpu::Device& device, gpu::PipelineSet& pipelines, Orbs& o,
                 const wgpu::BindGroupLayout& frame, uint32_t capacity) {
  o.capacity = std::max(capacity, 1u);
  o.staged.reserve(o.capacity);
  GpuParams p{};
  for (size_t i = 0; i < std::size(kLooks); ++i) {
    const OrbLook& l = kLooks[i];
    p.looks[i] = {l.radius_m,
                  l.long_by,
                  l.heart,
                  l.corona,
                  {l.rgb[0], l.rgb[1], l.rgb[2]},
                  l.veins,
                  l.heart_keys,
                  l.body_keys,
                  l.vein_scale,
                  l.turns_hz,
                  l.grow_s,
                  {l.heart_rgb[0], l.heart_rgb[1], l.heart_rgb[2]}};
  }
  o.params = make_buffer(device, "orbs.params", sizeof p, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(o.params, 0, &p, sizeof p);
  o.list = make_buffer(device, "orbs.list", uint64_t{o.capacity} * sizeof(GpuOrb),
                       BU::Storage | BU::CopyDst);
  o.layout = make_layout(device, "orbs", {Slot::uniform, Slot::storage_read, Slot::depth},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule m = gpu::create_shader(device, wgsl::orbs, "orbs");
  wgpu::BlendState over{}, most{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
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
  fragment.entryPoint = "fs_orb";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Greater;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "orbs";
  desc.layout = make_pipeline_layout(device, "orbs", {frame, o.layout});
  desc.vertex.module = m;
  desc.vertex.entryPoint = "vs_orb";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  o.draw = pipelines.add_render(device, desc);
}

void bind_orb_targets(gpu::Device& device, Orbs& o, const FrameTargets& targets) {
  o.height = targets.height;
  o.group = make_group(device, "orbs", o.layout, {o.params, o.list, targets.depth_view});
}

void stage_orbs(Orbs& o, std::span<const Orb> orbs, const FrameView& view) {
  o.staged.clear();
  o.dropped = 0;
  for (const Orb& b : orbs) {
    if (b.look == nullptr || b.age_s < 0) continue;
    if (o.staged.size() >= o.capacity) {
      ++o.dropped;
      continue;
    }
    GpuOrb g{};
    for (int k = 0; k < 3; ++k) {
      g.at[k] = static_cast<float>(b.at[k] - view.eye[k]);
      g.way[k] = b.way[k];
    }
    g.age = b.age_s;
    g.look = static_cast<uint32_t>(b.look - kLooks);
    g.tint = b.tint;
    g.seed = b.seed;
    o.staged.push_back(g);
  }
  o.count = static_cast<uint32_t>(o.staged.size());
}

void prepare_orbs(gpu::Device& device, Orbs& o, std::span<const Orb> orbs, const FrameView& view) {
  stage_orbs(o, orbs, view);
  if (o.count == 0) return;
  const float pixel = static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(o.height, 1u));
  device.queue.WriteBuffer(o.params, 0, &pixel, sizeof pixel);
  device.queue.WriteBuffer(o.list, 0, o.staged.data(), o.count * sizeof(GpuOrb));
}

void draw_orbs(const Orbs& o, const gpu::PipelineSet& pipelines, OverPass& over,
               const wgpu::BindGroup& frame) {
  if (o.count == 0) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, o.group);
  pass.SetPipeline(pipelines.render(o.draw));
  pass.Draw(6, o.count);
  ++over.rec.current().draws;
}

}  // namespace ge::render
