// The tethers' looks, their staging and their one pipeline.
//
// ge:summary The tethers' looks, staging from the eye, the pipeline and the draw
// ge:keywords render tether tethers looks stage_tethers pipeline tongue cable tentacle
// ge:skill render
// ge:test tests/render_swipe_test.cpp
#include "render/tether.hpp"

#include <algorithm>
#include <cmath>

#include "render/event_ring.hpp"
#include "render/tethers.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr TetherLook kLooks[] = {
    {.id = "tether.tongue"},
    {.id = "tether.cable",
     .goo = "goo.steel",
     .radius_m = 0.022f,
     .narrows = 1,
     .swells = 0.12f,
     .pulses_m = 0.8f,
     .runs_mps = 5,
     .rings = 0.8f,
     .sag = 0.1f,
     .glow = {0.2f, 1.0f, 0.35f},
     .glow_keys = 3},
    {.id = "tether.tentacle",
     .radius_m = 0.045f,
     .narrows = 0.3f,
     .swells = 0.2f,
     .pulses_m = 0.4f,
     .runs_mps = -1.5f,
     .rings = 0.45f,
     .sag = 0.02f,
     .whip = 0.26f,
     .reach_s = 0.14f},
    {.id = "tether.hook",
     .goo = "goo.steel",
     .radius_m = 0.012f,
     .narrows = 1,
     .swells = 0,
     .rings = 1,
     .sag = 0.01f,
     .whip = 0.05f},
};
constexpr int kMaxLooks = 8;
static_assert(std::size(kLooks) <= kMaxLooks);

// tethers.wgsl's Look.
struct GpuLook {
  float radius, narrows, swells, pulses;
  float runs, rings, sag, whip;
  float glow[3], reach;
  uint32_t goo, pad[3];
};

}  // namespace

std::span<const TetherLook> tether_looks() { return kLooks; }

const TetherLook* tether_look(std::string_view id) {
  for (const TetherLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

void create_tethers(gpu::Device& device, gpu::PipelineSet& pipelines, Tethers& t,
                    const wgpu::BindGroupLayout& frame, uint32_t capacity) {
  t.capacity = std::max(capacity, 1u);
  t.staged.reserve(t.capacity);
  GpuGooTable table;
  fill_goo(table);
  t.params = make_buffer(device, "tethers.params", sizeof table, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(t.params, 0, &table, sizeof table);
  GpuLook looks[kMaxLooks]{};
  for (size_t i = 0; i < std::size(kLooks); ++i) {
    const TetherLook& l = kLooks[i];
    const float k = l.glow_keys;
    looks[i] = {l.radius_m,
                l.narrows,
                l.swells,
                l.pulses_m,
                l.runs_mps,
                l.rings,
                l.sag,
                l.whip,
                {l.glow[0] * k, l.glow[1] * k, l.glow[2] * k},
                l.reach_s,
                goo_index(goo_kind(l.goo)),
                {}};
  }
  t.looks = make_buffer(device, "tethers.looks", sizeof looks, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(t.looks, 0, looks, sizeof looks);
  t.list = make_buffer(device, "tethers.list", uint64_t{t.capacity} * sizeof(GpuTether),
                       BU::Storage | BU::CopyDst);
  t.layout = make_layout(device, "tethers", {Slot::uniform, Slot::uniform, Slot::storage_read},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  t.p_draw =
      add_over_pipeline(device, pipelines,
                        {.label = "tethers",
                         .module = gpu::create_shader(device, wgsl::tethers, "tethers"),
                         .vertex = "vs_tether",
                         .fragment = "fs_tether",
                         .layout = make_pipeline_layout(device, "tethers", {frame, t.layout}),
                         .cull = wgpu::CullMode::Back});
}

void bind_tether_targets(gpu::Device& device, Tethers& t, const FrameTargets& targets) {
  t.height = targets.height;
  t.group = make_group(device, "tethers", t.layout, {t.params, t.looks, t.list});
}

void stage_tethers(Tethers& t, std::span<const Tether> tethers, const FrameView& view) {
  t.staged.clear();
  t.dropped = 0;
  for (const Tether& b : tethers) {
    if (b.look == nullptr || b.age_s < 0 || b.gone_s >= kTetherLetGo) continue;
    if (t.staged.size() >= t.capacity) {
      ++t.dropped;
      continue;
    }
    GpuTether o{};
    float to[3] = {b.toward[0], b.toward[1], b.toward[2]};
    float l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    o.share = std::clamp(l, 0.4f, 0.85f);
    if (l < 1e-3f) {
      to[0] = 0.33f, to[1] = 0.87f, to[2] = 0.37f;
      l = 1;
      o.share = 0.55f;
    }
    for (int k = 0; k < 3; ++k) {
      o.from[k] = static_cast<float>(b.from[k] - view.eye[k]);
      o.to[k] = static_cast<float>(b.to[k] - view.eye[k]);
      o.light[k] = b.light[k];
      o.way[k] = to[k] / l;
    }
    o.age = b.age_s;
    o.gone = std::max(b.gone_s, 0.0f);
    o.look = static_cast<uint32_t>(b.look - kLooks);
    o.seed = b.seed;
    t.staged.push_back(o);
  }
  t.count = static_cast<uint32_t>(t.staged.size());
}

void prepare_tethers(gpu::Device& device, Tethers& t, std::span<const Tether> tethers,
                     const FrameView& view) {
  stage_tethers(t, tethers, view);
  if (t.count == 0) return;
  const float clock[2] = {0, pixel_at_metre(view, t.height)};
  device.queue.WriteBuffer(t.params, 0, clock, sizeof clock);
  device.queue.WriteBuffer(t.list, 0, t.staged.data(), t.count * sizeof(GpuTether));
}

void draw_tethers(const Tethers& t, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame) {
  if (t.count == 0) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, t.group);
  pass.SetPipeline(pipelines.render(t.p_draw));
  pass.Draw(6 * kTetherRings * kTetherSides, t.count);
  ++over.rec.current().draws;
}

}  // namespace ge::render
