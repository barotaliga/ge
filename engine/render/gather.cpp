// The wind-ups' looks, their staging and their one pipeline.
//
// ge:summary The gathers' looks, how one swells and lets go, staging from the eye, the draw
// ge:keywords render gather gathers looks gather_power stage_gathers pipeline
// ge:skill render
// ge:test tests/render_swipe_test.cpp
#include "render/gather.hpp"

#include <algorithm>
#include <cmath>

#include "render/event_ring.hpp"
#include "render/gathers.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr GatherLook kLooks[] = {
    {.id = "gather.storm", .keys = 6, .heart_m = 0.09f, .reach_m = 1.1f, .motes = 32, .arcs = 1},
    {.id = "gather.forge",
     .rgb = {1.0f, 0.36f, 0.06f},
     .keys = 5,
     .heart_m = 0.035f,
     .reach_m = 0.35f,
     .mote_m = 0.004f,
     .motes = 26,
     .drawn_s = 0.45f,
     .swirl = 1.2f,
     .climbs = 1},
    {.id = "gather.venom",
     .rgb = {0.4f, 0.95f, 0.08f},
     .keys = 2.6f,
     .heart_m = 0.06f,
     .reach_m = 0.4f,
     .mote_m = 0.007f,
     .motes = 16,
     .drawn_s = 0.3f},
    {.id = "gather.void",
     .rgb = {0.6f, 0.14f, 1.0f},
     .keys = 4,
     .heart_m = 0.09f,
     .reach_m = 1.0f,
     .motes = 30,
     .drawn_s = 0.5f,
     .swirl = 4.2f},
    {.id = "gather.lava",
     .rgb = {1.0f, 0.3f, 0.03f},
     .keys = 6,
     .heart_m = 0.16f,
     .reach_m = 1.3f,
     .mote_m = 0.012f,
     .motes = 32,
     .drawn_s = 0.6f},
    {.id = "gather.charge",
     .rgb = {0.45f, 0.75f, 1.0f},
     .heart_m = 0.05f,
     .reach_m = 0.5f,
     .motes = 20},
    {.id = "gather.green",
     .rgb = {0.12f, 1.0f, 0.18f},
     .keys = 6,
     .heart_m = 0.16f,
     .reach_m = 1.3f,
     .mote_m = 0.008f,
     .motes = 32,
     .drawn_s = 0.5f,
     .swirl = 3.4f},
};
constexpr int kMaxLooks = 8;
static_assert(std::size(kLooks) <= kMaxLooks);

// gathers.wgsl's Look and Params.
struct GpuLook {
  float rgb[3], heart;
  float reach, mote, motes, drawn;
  float swirl, arcs, climbs, pad;
};
struct GpuParams {
  float pixel, pad[3];
  GpuLook looks[kMaxLooks];
};

}  // namespace

std::span<const GatherLook> gather_looks() { return kLooks; }

const GatherLook* gather_look(std::string_view id) {
  for (const GatherLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

float gather_power(float age_s, float lasts_s) {
  if (age_s <= 0) return 0;
  const float k = std::min(age_s / std::max(lasts_s, 1e-3f), 1.0f);
  const float over = std::max(age_s - lasts_s, 0.0f) / kGatherLetGo;
  // It fills slowly, then all at once; let go it doubles for a moment and is out.
  return over > 0 ? std::max(1 - over, 0.0f) * (1 + 1.2f * over) : k * k * (0.35f + 0.65f * k);
}

void create_gathers(gpu::Device& device, gpu::PipelineSet& pipelines, Gathers& g,
                    const wgpu::BindGroupLayout& frame, uint32_t capacity) {
  g.capacity = std::max(capacity, 1u);
  g.staged.reserve(g.capacity);
  GpuParams p{};
  for (size_t i = 0; i < std::size(kLooks); ++i) {
    const GatherLook& l = kLooks[i];
    p.looks[i] = {{l.rgb[0] * l.keys, l.rgb[1] * l.keys, l.rgb[2] * l.keys},
                  l.heart_m,
                  l.reach_m,
                  l.mote_m,
                  std::min(l.motes, static_cast<float>(kGatherMotes)),
                  l.drawn_s,
                  l.swirl,
                  l.arcs,
                  l.climbs,
                  0};
  }
  g.params = make_buffer(device, "gathers.params", sizeof p, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(g.params, 0, &p, sizeof p);
  g.list = make_buffer(device, "gathers.list", uint64_t{g.capacity} * sizeof(GpuGather),
                       BU::Storage | BU::CopyDst);
  g.layout = make_layout(device, "gathers", {Slot::uniform, Slot::storage_read, Slot::depth},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  g.p_draw =
      add_over_pipeline(device, pipelines,
                        {.label = "gathers",
                         .module = gpu::create_shader(device, wgsl::gathers, "gathers"),
                         .vertex = "vs_gather",
                         .fragment = "fs_gather",
                         .layout = make_pipeline_layout(device, "gathers", {frame, g.layout})});
}

void bind_gather_targets(gpu::Device& device, Gathers& g, const FrameTargets& targets) {
  g.height = targets.height;
  g.group = make_group(device, "gathers", g.layout, {g.params, g.list, targets.depth_view});
}

void stage_gathers(Gathers& g, std::span<const Gather> gathers, const FrameView& view) {
  g.staged.clear();
  g.dropped = 0;
  for (const Gather& b : gathers) {
    const float power = gather_power(b.age_s, b.lasts_s);
    if (b.look == nullptr || power <= 0) continue;
    if (g.staged.size() >= g.capacity) {
      ++g.dropped;
      continue;
    }
    GpuGather o{};
    for (int k = 0; k < 3; ++k) {
      o.a[k] = static_cast<float>(b.a[k] - view.eye[k]);
      o.b[k] = static_cast<float>(b.b[k] - view.eye[k]);
    }
    o.age = b.age_s;
    o.lasts = b.lasts_s;
    o.power = power;
    o.scale = b.scale;
    o.look = static_cast<uint32_t>(b.look - kLooks);
    o.seed = b.seed;
    g.staged.push_back(o);
  }
  g.count = static_cast<uint32_t>(g.staged.size());
}

void prepare_gathers(gpu::Device& device, Gathers& g, std::span<const Gather> gathers,
                     const FrameView& view) {
  stage_gathers(g, gathers, view);
  if (g.count == 0) return;
  const float pixel = pixel_at_metre(view, g.height);
  device.queue.WriteBuffer(g.params, 0, &pixel, sizeof pixel);
  device.queue.WriteBuffer(g.list, 0, g.staged.data(), g.count * sizeof(GpuGather));
}

void draw_gathers(const Gathers& g, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame) {
  if (g.count == 0) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, g.group);
  pass.SetPipeline(pipelines.render(g.p_draw));
  pass.Draw(6 * (1 + kGatherMotes), g.count);
  ++over.rec.current().draws;
}

}  // namespace ge::render
