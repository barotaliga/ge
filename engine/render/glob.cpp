// The living projectiles' looks, their staging and their one pipeline.
//
// ge:summary The globs' looks, staging from the eye, the pipeline and the draw
// ge:keywords render glob globs looks stage_globs pipeline acid lava flesh void phlegm
// ge:skill render
// ge:test tests/render_glob_test.cpp
#include "render/glob.hpp"

#include <algorithm>
#include <cmath>

#include "render/event_ring.hpp"
#include "render/globs.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr GlobLook kLooks[] = {
    {.id = "glob.acid", .radius_m = 0.13f},
    {.id = "glob.phlegm",
     .goo = "goo.phlegm",
     .radius_m = 0.11f,
     .trails = 1.1f,
     .wobble = 1.3f,
     .drops_hz = 16,
     .drop_m = 0.018f},
    {.id = "glob.lava",
     .goo = "goo.lava",
     .radius_m = 0.34f,
     .trails = 0.55f,
     .wobble = 0.7f,
     .lump = 0.34f,
     .turns_hz = 0.7f,
     .molten = 0.72f,
     .cools_s = 5,
     .drops_hz = 26,
     .drop_m = 0.05f,
     .drop_s = 0.9f,
     .grow_s = 0.12f},
    {.id = "glob.flesh",
     .goo = "goo.flesh",
     .radius_m = 0.15f,
     .trails = 0,
     .wobble = 0,
     .lump = 0.62f,
     .bone = 1.35f,
     .turns_hz = 1.9f,
     .drops_hz = 22,
     .drop_m = 0.02f},
    {.id = "glob.void",
     .goo = "goo.void",
     .radius_m = 0.17f,
     .trails = 0,
     .wobble = 0.35f,
     .lump = 0.12f,
     .spikes = 0.75f,
     .turns_hz = 0.5f,
     .drops_hz = 20,
     .drop_m = 0.017f,
     .drop_s = 0.5f,
     .grow_s = 0.15f},
};
constexpr int kMaxLooks = 8;
static_assert(std::size(kLooks) <= kMaxLooks);

// globs.wgsl's Look.
struct GpuLook {
  float trails, wobble, lump, spikes;
  float bone, turns, molten, cools;
  float drops_hz, drop_m, drop_s, grow;
  uint32_t goo, pad[3];
};

}  // namespace

std::span<const GlobLook> glob_looks() { return kLooks; }

const GlobLook* glob_look(std::string_view id) {
  for (const GlobLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

float glob_after_s(const GlobLook& look) { return look.drop_s; }

void create_globs(gpu::Device& device, gpu::PipelineSet& pipelines, Globs& g,
                  const wgpu::BindGroupLayout& frame, uint32_t capacity) {
  g.capacity = std::max(capacity, 1u);
  g.staged.reserve(g.capacity);
  GpuGooTable table;
  fill_goo(table);
  g.params = make_buffer(device, "globs.params", sizeof table, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(g.params, 0, &table, sizeof table);
  GpuLook looks[kMaxLooks]{};
  for (size_t i = 0; i < std::size(kLooks); ++i) {
    const GlobLook& l = kLooks[i];
    looks[i] = {l.trails,
                l.wobble,
                l.lump,
                l.spikes,
                l.bone,
                l.turns_hz,
                l.molten,
                l.cools_s,
                l.drops_hz,
                l.drop_m,
                l.drop_s,
                l.grow_s,
                goo_index(goo_kind(l.goo)),
                {}};
  }
  g.looks = make_buffer(device, "globs.looks", sizeof looks, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(g.looks, 0, looks, sizeof looks);
  g.list = make_buffer(device, "globs.list", uint64_t{g.capacity} * sizeof(GpuGlob),
                       BU::Storage | BU::CopyDst);
  g.layout =
      make_layout(device, "globs", {Slot::uniform, Slot::uniform, Slot::storage_read, Slot::depth},
                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  g.p_draw =
      add_over_pipeline(device, pipelines,
                        {.label = "globs",
                         .module = gpu::create_shader(device, wgsl::globs, "globs"),
                         .vertex = "vs_glob",
                         .fragment = "fs_glob",
                         .layout = make_pipeline_layout(device, "globs", {frame, g.layout})});
}

void bind_glob_targets(gpu::Device& device, Globs& g, const FrameTargets& targets) {
  g.height = targets.height;
  g.group = make_group(device, "globs", g.layout, {g.params, g.looks, g.list, targets.depth_view});
}

void stage_globs(Globs& g, std::span<const Glob> globs, const FrameView& view) {
  g.staged.clear();
  g.dropped = 0;
  for (const Glob& b : globs) {
    if (b.look == nullptr || b.age_s < 0 || b.gone_s > glob_after_s(*b.look)) continue;
    if (g.staged.size() >= g.capacity) {
      ++g.dropped;
      continue;
    }
    GpuGlob o{};
    float to[3] = {b.toward[0], b.toward[1], b.toward[2]};
    float l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    o.share = std::clamp(l, 0.4f, 0.85f);
    if (l < 1e-3f) {
      to[0] = 0.33f, to[1] = 0.87f, to[2] = 0.37f;
      l = 1;
      o.share = 0.55f;
    }
    for (int k = 0; k < 3; ++k) {
      o.at[k] = static_cast<float>(b.at[k] - view.eye[k]);
      o.way[k] = b.way[k];
      o.light[k] = b.light[k];
      o.to[k] = to[k] / l;
    }
    o.radius = b.look->radius_m * b.scale;
    o.speed = b.speed;
    o.age = b.age_s;
    o.gone = std::max(b.gone_s, 0.0f);
    o.look = static_cast<uint32_t>(b.look - kLooks);
    o.seed = b.seed;
    g.staged.push_back(o);
  }
  // Far ones first: a body hides what is behind it.
  std::stable_sort(g.staged.begin(), g.staged.end(), [](const GpuGlob& a, const GpuGlob& b) {
    const auto far = [](const GpuGlob& x) {
      return x.at[0] * x.at[0] + x.at[1] * x.at[1] + x.at[2] * x.at[2];
    };
    return far(a) > far(b);
  });
  g.count = static_cast<uint32_t>(g.staged.size());
}

void prepare_globs(gpu::Device& device, Globs& g, std::span<const Glob> globs,
                   const FrameView& view) {
  stage_globs(g, globs, view);
  if (g.count == 0) return;
  const float clock[2] = {0, pixel_at_metre(view, g.height)};
  device.queue.WriteBuffer(g.params, 0, clock, sizeof clock);
  device.queue.WriteBuffer(g.list, 0, g.staged.data(), g.count * sizeof(GpuGlob));
}

void draw_globs(const Globs& g, const gpu::PipelineSet& pipelines, OverPass& over,
                const wgpu::BindGroup& frame) {
  if (g.count == 0) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, g.group);
  pass.SetPipeline(pipelines.render(g.p_draw));
  pass.Draw(6 * (1 + kGlobDrops), g.count);
  ++over.rec.current().draws;
}

}  // namespace ge::render
