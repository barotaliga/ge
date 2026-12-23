// The swings' looks, their nodes and their one pipeline.
//
// ge:summary The swipes' looks, a swing's nodes linked and laid, the pipeline and the draw
// ge:keywords render swipe swipes looks nodes lay_swipe begin_swipe pipeline
// ge:skill render
// ge:test tests/render_swipe_test.cpp
#include "render/swipe.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "render/swipes.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr SwipeLook kLooks[] = {
    {.id = "swipe.blade"},
    {.id = "swipe.hot",
     .life_s = 0.34f,
     .smear = 0.16f,
     .glint = 0.5f,
     .from = 0.15f,
     .glow = {1.0f, 0.33f, 0.05f},
     .glow_keys = 5},
    {.id = "swipe.claws",
     .life_s = 0.26f,
     .smear = 0.52f,
     .body = {0.6f, 0.52f, 0.42f},
     .lines = 4,
     .line_m = 0.026f,
     .edge = 0,
     .glint = 0.5f,
     .from = 0},
    {.id = "swipe.saw",
     .life_s = 0.13f,
     .smear = 0.34f,
     .body = {0.45f, 0.44f, 0.43f},
     .edge = 0.8f,
     .glint = 1.4f,
     .from = 0.1f},
    {.id = "swipe.tail",
     .life_s = 0.3f,
     .smear = 0.22f,
     .body = {0.6f, 0.58f, 0.54f},
     .edge = 0.25f,
     .glint = 0,
     .from = 0.35f},
};
constexpr int kMaxLooks = 8;
static_assert(std::size(kLooks) <= kMaxLooks);

// swipes.wgsl's Look and Params.
struct GpuLook {
  float body[3], life;
  float glow[3], smear;
  float lines, line_m, edge, glint;
  float from, pad[3];
};
// A swing's front: how far its tip has come, and how long ago it was last laid, s.
struct GpuFront {
  float along, since, pad[2];
};
struct GpuParams {
  float now, pixel, pad[2];
  GpuFront fronts[kSwipeSwings];
  GpuLook looks[kMaxLooks];
};
constexpr uint32_t kSteps = 6;  // between two nodes
constexpr double kHeld = 0.25;  // s: a gap longer than this starts the sheet afresh

}  // namespace

std::span<const SwipeLook> swipe_looks() { return kLooks; }

const SwipeLook* swipe_look(std::string_view id) {
  for (const SwipeLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

void create_swipes(gpu::Device& device, gpu::PipelineSet& pipelines, Swipes& s,
                   const wgpu::BindGroupLayout& frame, uint32_t capacity) {
  s.events.ring.resize(std::max(capacity, 2u));
  GpuParams p{};
  for (size_t i = 0; i < std::size(kLooks); ++i) {
    const SwipeLook& l = kLooks[i];
    GpuLook& o = p.looks[i];
    for (int k = 0; k < 3; ++k) {
      o.body[k] = l.body[k];
      o.glow[k] = l.glow[k] * l.glow_keys;
    }
    o.life = l.life_s;
    o.smear = l.smear;
    o.lines = l.lines;
    o.line_m = l.line_m;
    o.edge = l.edge;
    o.glint = l.glint;
    o.from = l.from;
  }
  s.params = make_buffer(device, "swipes.params", sizeof p, BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(s.params, 0, &p, sizeof p);
  s.events.buffer = make_buffer(device, "swipes.list", s.events.ring.size() * sizeof(GpuSwipeNode),
                                BU::Storage | BU::CopyDst);
  s.layout = make_layout(device, "swipes", {Slot::uniform, Slot::storage_read, Slot::depth},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  s.p_draw =
      add_over_pipeline(device, pipelines,
                        {.label = "swipes",
                         .module = gpu::create_shader(device, wgsl::swipes, "swipes"),
                         .vertex = "vs_swipe",
                         .fragment = "fs_swipe",
                         .layout = make_pipeline_layout(device, "swipes", {frame, s.layout})});
}

void bind_swipe_targets(gpu::Device& device, Swipes& s, const FrameTargets& targets) {
  s.height = targets.height;
  s.group = make_group(device, "swipes", s.layout, {s.params, s.events.buffer, targets.depth_view});
}

uint32_t begin_swipe(Swipes& s, const SwipeLook& look, uint32_t seed) {
  const uint32_t id = ++s.begun;
  Swipes::Swing& g = s.swings[id % kSwipeSwings];
  g = Swipes::Swing{};
  g.id = id;
  g.look = &look;
  g.seed = seed;
  return id;
}

void lay_swipe(Swipes& s, uint32_t id, const SwipeNode& node) {
  Swipes::Swing& g = s.swings[id % kSwipeSwings];
  if (g.id != id || g.look == nullptr) return;
  if (g.last != kNoSwipeNode && node.t_s - g.t_s > kHeld) g.last = kNoSwipeNode;
  GpuSwipeNode n{};
  double far = 0;
  for (int k = 0; k < 3; ++k) {
    n.root[k] = static_cast<float>(node.root[k]);
    n.tip[k] = static_cast<float>(node.tip[k]);
    n.light[k] = node.light[k];
    const double by = node.tip[k] - g.tip[k];
    far += by * by;
    g.tip[k] = node.tip[k];
  }
  if (g.last == kNoSwipeNode) {
    g.along = 0;
  } else {
    g.along += static_cast<float>(std::sqrt(far));
  }
  n.serial = static_cast<uint32_t>(s.events.added);
  n.look = static_cast<uint32_t>(g.look - kLooks);
  n.prev = g.last;
  n.seed = g.seed;
  n.along = g.along;
  n.swing = id % kSwipeSwings;
  add_event(s.events, n, node.t_s);
  g.last = n.serial;
  g.t_s = node.t_s;
}

void clear_swipes(Swipes& s) {
  clear_events(s.events);
  for (Swipes::Swing& g : s.swings) g = Swipes::Swing{};
}

void prepare_swipes(gpu::Device& device, Swipes& s, const FrameView& view) {
  if (!swipes_live(s)) return;
  const float now = age_events(s.events, view.time_s, [](const GpuSwipeNode& g, float age) {
    return age >= kLooks[g.look].life_s;
  });
  send_events(device, s.events);
  struct {
    float now, pixel, pad[2];
    GpuFront fronts[kSwipeSwings];
  } head{now, pixel_at_metre(view, s.height), {}, {}};
  static_assert(sizeof head == offsetof(GpuParams, looks));
  for (uint32_t i = 0; i < kSwipeSwings; ++i) {
    const Swipes::Swing& g = s.swings[i];
    head.fronts[i] = {g.along, static_cast<float>(view.time_s - g.t_s), {}};
  }
  device.queue.WriteBuffer(s.params, 0, &head, sizeof head);
}

void draw_swipes(const Swipes& s, const gpu::PipelineSet& pipelines, OverPass& over,
                 const wgpu::BindGroup& frame) {
  if (!swipes_live(s)) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, s.group);
  pass.SetPipeline(pipelines.render(s.p_draw));
  draw_events(s.events, over, 6 * kSteps);
}

}  // namespace ge::render
