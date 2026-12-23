// The landings' looks, their records and their two pipelines.
//
// ge:summary The splats' looks, a landing folded into its record, the film's and the drops' draws
// ge:keywords render splat splats looks record splat_record film thrown pipeline
// ge:skill render
// ge:test tests/render_glob_test.cpp
#include "render/splat.hpp"

#include <algorithm>
#include <cmath>

#include "render/splats.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr SplatLook kLooks[] = {
    {.id = "splat.acid", .eats = 1, .stain = 0.5f, .froth = 1, .fumes = 1},
    {.id = "splat.phlegm",
     .goo = "goo.phlegm",
     .radius_m = 0.36f,
     .thick_m = 0.045f,
     .runs_m = 0.75f,
     .wet_s = 9,
     .stays_s = 4,
     .stain = 0.22f,
     .froth = 0.25f},
    {.id = "splat.lava",
     .goo = "goo.lava",
     .radius_m = 0.95f,
     .thick_m = 0.11f,
     .runs_m = 0.5f,
     .wet_s = 13,
     .stays_s = 6,
     .eats = 0.3f,
     .stain = 0.8f,
     .fumes = 0.8f,
     .fume_rgb = {0.2f, 0.18f, 0.17f},
     .cools_s = 3.4f,
     .drops = 22,
     .drop_m = 0.06f,
     .throw_mps = 5.2f},
    {.id = "splat.flesh",
     .goo = "goo.blood",
     .radius_m = 0.38f,
     .thick_m = 0.022f,
     .runs_m = 0.8f,
     .wet_s = 9,
     .stays_s = 10,
     .stain = 0.72f,
     .drops = 18,
     .drop_m = 0.024f,
     .throw_mps = 3},
    {.id = "splat.void",
     .goo = "goo.void",
     .radius_m = 0.6f,
     .thick_m = 0.07f,
     .runs_m = 0,
     .wet_s = 2.2f,
     .stays_s = 5,
     .stain = 0.6f,
     .fumes = 0.6f,
     .fume_rgb = {0.16f, 0.07f, 0.22f},
     .draws_in = 1,
     .glow_s = 1.2f,
     .drops = 20,
     .drop_m = 0.02f,
     .throw_mps = 5},
};
constexpr int kMaxLooks = 8;
static_assert(std::size(kLooks) <= kMaxLooks);

// splats.wgsl's Look.
struct GpuLook {
  float thick, runs, wet_s, stays_s;
  float eats, stain, froth, fumes;
  float fume_rgb[3], draws_in;
  float cools, glow_s, drops, drop_m;
  float thrown;
  uint32_t goo, pad[2];
};

void draw(const Splats& s, uint32_t pipeline, uint32_t vertices, const gpu::PipelineSet& pipelines,
          OverPass& over, const wgpu::BindGroup& frame) {
  if (!splats_live(s)) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, s.group);
  pass.SetPipeline(pipelines.render(pipeline));
  draw_events(s.events, over, vertices);
}

}  // namespace

std::span<const SplatLook> splat_looks() { return kLooks; }

const SplatLook* splat_look(std::string_view id) {
  for (const SplatLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

double splat_life(const SplatLook& look) { return double{look.wet_s} + look.stays_s; }

GpuSplat splat_record(const Splat& s) {
  const SplatLook& l = s.look ? *s.look : kLooks[0];
  GpuSplat g{};
  double to[3] = {s.toward[0], s.toward[1], s.toward[2]};
  double len = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
  g.share = static_cast<float>(std::clamp(len, 0.4, 0.85));
  if (len < 1e-3) {
    // From above and off the face, and a little aside: a flat light shows no thickness.
    to[0] = 0.4 + 0.5 * s.normal[0];
    to[1] = 0.8 + 0.4 * s.normal[1];
    to[2] = 0.3 + 0.5 * s.normal[2];
    len = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    g.share = 0.55f;
  }
  for (int k = 0; k < 3; ++k) {
    g.at[k] = static_cast<float>(s.at[k]);
    g.normal[k] = static_cast<float>(s.normal[k]);
    g.way[k] = static_cast<float>(s.way[k]);
    g.light[k] = s.light[k];
    g.to[k] = static_cast<float>(to[k] / len);
  }
  g.radius = l.radius_m * s.scale;
  g.floor_y = static_cast<float>(std::max(s.floor_y, -1e6));
  g.seed = s.seed;
  g.look = static_cast<uint32_t>(&l - kLooks);
  g.flags = s.on_body ? kSplatOnBody : 0u;
  // Off a creature only what is thrown shows, and the drops are down in a second and a half.
  g.life = s.on_body ? 1.5f : static_cast<float>(splat_life(l));
  return g;
}

void create_splats(gpu::Device& device, gpu::PipelineSet& pipelines, Splats& s,
                   const wgpu::BindGroupLayout& frame, uint32_t capacity) {
  s.events.ring.resize(std::max(capacity, 1u));
  GpuGooTable table;
  fill_goo(table);
  s.params = make_buffer(device, "splats.params", sizeof table, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(s.params, 0, &table, sizeof table);
  GpuLook looks[kMaxLooks]{};
  for (size_t i = 0; i < std::size(kLooks); ++i) {
    const SplatLook& l = kLooks[i];
    looks[i] = {l.thick_m,
                l.runs_m,
                l.wet_s,
                l.stays_s,
                l.eats,
                l.stain,
                l.froth,
                l.fumes,
                {l.fume_rgb[0], l.fume_rgb[1], l.fume_rgb[2]},
                l.draws_in,
                l.cools_s,
                l.glow_s,
                std::min(l.drops, static_cast<float>(kSplatDrops)),
                l.drop_m,
                l.throw_mps,
                goo_index(goo_kind(l.goo)),
                {}};
  }
  s.looks = make_buffer(device, "splats.looks", sizeof looks, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(s.looks, 0, looks, sizeof looks);
  s.events.buffer = make_buffer(device, "splats.list", s.events.ring.size() * sizeof(GpuSplat),
                                BU::Storage | BU::CopyDst);
  s.layout =
      make_layout(device, "splats", {Slot::uniform, Slot::uniform, Slot::storage_read, Slot::depth},
                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule m = gpu::create_shader(device, wgsl::splats, "splats");
  const wgpu::PipelineLayout layout = make_pipeline_layout(device, "splats", {frame, s.layout});
  s.p_film = add_over_pipeline(device, pipelines,
                               {.label = "splats.film",
                                .module = m,
                                .vertex = "vs_film",
                                .fragment = "fs_film",
                                .layout = layout,
                                .cull = wgpu::CullMode::Front});
  s.p_thrown = add_over_pipeline(device, pipelines,
                                 {.label = "splats.thrown",
                                  .module = m,
                                  .vertex = "vs_thrown",
                                  .fragment = "fs_thrown",
                                  .layout = layout});
}

void bind_splat_targets(gpu::Device& device, Splats& s, const FrameTargets& targets) {
  s.height = targets.height;
  s.group = make_group(device, "splats", s.layout,
                       {s.params, s.looks, s.events.buffer, targets.depth_view});
}

void add_splat(Splats& s, const Splat& splat) {
  add_event(s.events, splat_record(splat), splat.born_s);
}

void clear_splats(Splats& s) { clear_events(s.events); }

void prepare_splats(gpu::Device& device, Splats& s, const FrameView& view) {
  if (!splats_live(s)) return;
  const float now =
      age_events(s.events, view.time_s, [](const GpuSplat& g, float age) { return age >= g.life; });
  send_events(device, s.events);
  const float clock[2] = {now, pixel_at_metre(view, s.height)};
  device.queue.WriteBuffer(s.params, 0, clock, sizeof clock);
}

void draw_splat_films(const Splats& s, const gpu::PipelineSet& pipelines, OverPass& over,
                      const wgpu::BindGroup& frame) {
  draw(s, s.p_film, 36, pipelines, over, frame);
}

void draw_splat_thrown(const Splats& s, const gpu::PipelineSet& pipelines, OverPass& over,
                       const wgpu::BindGroup& frame) {
  draw(s, s.p_thrown, 6 * (kSplatDrops + kSplatPuffs), pipelines, over, frame);
}

}  // namespace ge::render
