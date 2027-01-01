// The strands' rings: a thing's nodes laid evenly along its way with one riding on it, what is
// new uploaded, the gusts, and the two pipelines (the gas and the bubbles).
//
// ge:summary The trails' rings and pipelines: nodes laid evenly, the head moved, upload, draw
// ge:keywords render strands ring upload lay_strand walk_to gust pipelines gas bubbles
// ge:keywords create_strands
// ge:skill render
// ge:test tests/render_strand_test.cpp
#include "render/strands.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/size.hpp"
#include "render/strands.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr int kMaxLooks = 13;
constexpr double kGapM = 6, kGapS = 0.25;
constexpr double kPaceS = 0.04;  // s: a thing's pace is evened out over this
constexpr double kEpochS = 900;  // render/strikes.cpp's: a float's ages stay exact
constexpr uint32_t kGasVerts = 6;
constexpr uint32_t kBubbleVerts = 6 * 6;  // up to six a node; the fizz's vertices come after them

// strands.wgsl's Look, a vec4 a row.
struct GpuLook {
  float width, spread, thick, keep;
  float rise, wander, broken, life;
  float albedo[3], burns;
  float glow[3], glow_s;
  float glow_m, bubbles, coil, turn;
  float stir, pad[3];
};
struct GpuParams {
  float now, pixel, lit, pad;
  Strands::Gust gusts[kStrandGusts];
  float lights[2 * kGasLights][4];
  GpuLook looks[kMaxLooks];
};

GpuStrandNode& node_of(Strands& s, uint32_t serial) { return s.ring[serial % s.settings.capacity]; }

uint32_t push_node(Strands& s, const GpuStrandNode& n) {
  const uint32_t serial = s.added++;
  GpuStrandNode& g = node_of(s, serial);
  g = n;
  g.serial = serial;
  if (n.kind & kStrandWet) s.wet_until = s.added;
  return serial;
}

GpuStrandNode make_node(const Strands& s, const Strands::Flying& f, const double at[3], double t_s,
                        double along, const StrandPoint& p, const float way[3]) {
  const StrandLook& look = strand_looks()[f.look];
  GpuStrandNode n{};
  for (int k = 0; k < 3; ++k) {
    n.at[k] = static_cast<float>(at[k]);
    n.light[k] = p.light[k];
    n.drift[k] = look.every_s > 0 ? f.pace[k] : -way[k] * look.kick_mps;
  }
  n.born = static_cast<float>(t_s - s.epoch);
  n.kind = f.look | (p.wet ? kStrandWet : 0u);
  n.along = static_cast<float>(along);
  n.prev = f.held;
  n.seed = f.seed;
  n.tint = p.tint;
  return n;
}

Strands::Flying* flying_of(Strands& s, uint32_t id) {
  Strands::Flying& f = s.flying[id % s.settings.flying];
  return id != 0 && f.id == id ? &f : nullptr;
}

// A seeping look's `along` in a second: what has left climbs, and its curls and its noise with it.
double seep_mps(const StrandLook& look) { return 2.0 * look.rise_mps; }

// The nodes from where `f` last left one to `p`, one every `gap` m, or a seeping look's a beat;
// `f.head` is not touched.
void walk_to(Strands& s, Strands::Flying& f, const StrandPoint& p, float gap, float way[3]) {
  double d[3], l = 0;
  for (int k = 0; k < 3; ++k) {
    d[k] = p.at[k] - f.at[k];
    l += d[k] * d[k];
  }
  l = std::sqrt(l);
  // The way it goes is its pace's, evened out: a place that comes in steps, or a hair behind the
  // last, does not turn what it throws back.
  const float pace = std::hypot(f.pace[0], f.pace[1], f.pace[2]);
  for (int k = 0; k < 3; ++k) {
    way[k] = pace > 1e-3f ? f.pace[k] / pace : l > 1e-6 ? static_cast<float>(d[k] / l) : 0.0f;
  }
  const double from_s = f.t_s, from[3] = {f.at[0], f.at[1], f.at[2]};
  const StrandLook& look = strand_looks()[f.look];
  const bool seeps = look.every_s > 0;
  const double step = seeps ? look.every_s : gap;
  const double whole = seeps ? p.t_s - f.t_s : l;
  for (int i = 1; i * step < whole; ++i) {
    const double u = i * step / whole;
    double q[3];
    for (int k = 0; k < 3; ++k) q[k] = from[k] + d[k] * u;
    const double t = from_s + (p.t_s - from_s) * u;
    f.along += seeps ? step * seep_mps(look) : step;
    const GpuStrandNode n = make_node(s, f, q, t, f.along, p, way);
    if (f.head != kStrandNone) {
      // The node that rode on the thing stays here, and another takes its place.
      const uint32_t serial = f.head;
      node_of(s, serial) = n;
      node_of(s, serial).serial = serial;
      s.moved.push_back(serial);
      f.held = serial;
      f.head = kStrandNone;
    } else {
      f.held = push_node(s, n);
    }
    for (int k = 0; k < 3; ++k) f.at[k] = q[k];
    f.t_s = t;
  }
}

}  // namespace

void reset_strands(Strands& s, const StrandSettings& settings) {
  s.settings = settings;
  s.settings.capacity = std::max(settings.capacity, 16u);
  s.settings.flying = std::max(settings.flying, 1u);
  s.ring.assign(s.settings.capacity, GpuStrandNode{});
  s.flying.assign(s.settings.flying, Strands::Flying{});
  s.moved.clear();
  s.moved.reserve(s.settings.capacity);
}

void create_strands(gpu::Device& device, gpu::PipelineSet& pipelines, Strands& s,
                    const wgpu::BindGroupLayout& frame, const StrandSettings& settings) {
  reset_strands(s, settings);
  s.params = make_buffer(device, "strands.params", sizeof(GpuParams), BU::Uniform | BU::CopyDst);
  GpuParams p{};
  int at = 0;
  for (const StrandLook& l : strand_looks()) {
    GpuLook& g = p.looks[at++];
    g = {l.width_m,  l.spread_m,
         l.thick,    l.keep,
         l.rise_mps, l.wander_m,
         l.broken,   l.life_s,
         {},         l.burns ? 1.0f : 0.0f,
         {},         l.glow_s,
         l.glow_m,   0,
         l.coil_m,   6.2831853f / l.coil_turn_m,
         l.stir_mps, {}};
    g.bubbles = static_cast<float>(l.bubbles);
    for (int k = 0; k < 3; ++k) {
      g.albedo[k] = l.albedo[k];
      g.glow[k] = l.glow[k] * l.glow_keys;
    }
  }
  device.queue.WriteBuffer(s.params, 0, &p, sizeof p);
  s.list =
      make_buffer(device, "strands.ring", uint64_t{s.settings.capacity} * sizeof(GpuStrandNode),
                  BU::Storage | BU::CopyDst);
  s.layout = make_layout(device, "strands", {Slot::uniform, Slot::storage_read, Slot::depth},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule m = gpu::create_shader(device, wgsl::strands, "strands");
  const auto make = [&](const char* label, const char* vs, const char* fs,
                        wgpu::CompareFunction compare) {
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
    fragment.entryPoint = fs;
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    depth.depthCompare = compare;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = label;
    desc.layout = make_pipeline_layout(device, label, {frame, s.layout});
    desc.vertex.module = m;
    desc.vertex.entryPoint = vs;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    return pipelines.add_render(device, desc);
  };
  s.gas = make("strands.gas", "vs_gas", "fs_gas", wgpu::CompareFunction::Always);
  s.bubbles = make("strands.bubbles", "vs_bubble", "fs_bubble", wgpu::CompareFunction::Greater);
}

void bind_strand_targets(gpu::Device& device, Strands& s, const FrameTargets& targets) {
  s.height = targets.height;
  s.group = make_group(device, "strands", s.layout, {s.params, s.list, targets.depth_view});
}

uint32_t begin_strand(Strands& s, const StrandLook& look, uint32_t seed) {
  // The next seat, or, taken, the free or longest untouched one of the few after it.
  uint32_t best = s.next_id;
  for (uint32_t k = 0; k < std::min(s.settings.flying, 16u); ++k) {
    const uint32_t id = s.next_id + k;
    const Strands::Flying& f = s.flying[id % s.settings.flying];
    const Strands::Flying& b = s.flying[best % s.settings.flying];
    if (f.id == 0) {
      best = id;
      break;
    }
    if (f.last_s < b.last_s) best = id;
  }
  if (best == 0) best = s.settings.flying;
  s.next_id = best + 1;
  Strands::Flying& f = s.flying[best % s.settings.flying];
  f = {};
  f.id = best;
  f.look = static_cast<uint32_t>(&look - strand_looks().data());
  f.seed = seed;
  return best;
}

bool lay_strand(Strands& s, uint32_t id, const StrandPoint& p) {
  Strands::Flying* f = flying_of(s, id);
  if (!f) return false;
  if (s.added == 0) s.epoch = p.t_s;
  float way[3] = {0, 0, 0};
  double far = 0;
  for (int k = 0; k < 3; ++k) far += (p.at[k] - f->at[k]) * (p.at[k] - f->at[k]);
  const bool first = f->held == kStrandNone;
  const bool gap =
      !first && (p.t_s - f->last_s > kGapS || p.t_s < f->last_s || far > kGapM * kGapM);
  const double dt = p.t_s - f->last_s;
  if (!first && !gap && dt > 1e-5) {
    // How it moves; the first time it is known it holds for the node it began with too.
    const auto by = f->fresh ? 1.0f : static_cast<float>(1 - std::exp(-dt / kPaceS));
    for (int k = 0; k < 3; ++k) {
      f->pace[k] += (static_cast<float>((p.at[k] - f->last[k]) / dt) - f->pace[k]) * by;
    }
    if (f->fresh && strand_looks()[f->look].every_s > 0) {
      GpuStrandNode& n = node_of(s, f->held);
      std::copy_n(f->pace, 3, n.drift);
      s.moved.push_back(f->held);
    }
    f->fresh = false;
  }
  f->last_s = p.t_s;
  std::copy_n(p.at, 3, f->last);
  if (first || gap) {
    f->fresh = true;
    f->held = f->head = kStrandNone;
    for (int k = 0; k < 3; ++k) f->at[k] = p.at[k];
    f->t_s = p.t_s;
    f->held = push_node(s, make_node(s, *f, p.at, p.t_s, f->along, p, way));
    return true;
  }
  const StrandLook& look = strand_looks()[f->look];
  walk_to(s, *f, p, look.spacing_m, way);
  double rest = 0;
  for (int k = 0; k < 3; ++k) rest += (p.at[k] - f->at[k]) * (p.at[k] - f->at[k]);
  rest = look.every_s > 0 ? (p.t_s - f->t_s) * seep_mps(look) : std::sqrt(rest);
  GpuStrandNode n = make_node(s, *f, p.at, p.t_s, f->along + rest, p, way);
  if (look.rest_s > 0 && f->head != kStrandNone && p.t_s - f->t_s > double{look.rest_s}) {
    // It lies still, or nearly: what rode on it stays here all the same.
    n.serial = f->head;
    node_of(s, f->head) = n;
    s.moved.push_back(f->head);
    f->held = f->head;
    f->head = kStrandNone;
    f->along += rest;
    for (int k = 0; k < 3; ++k) f->at[k] = p.at[k];
    f->t_s = p.t_s;
    n = make_node(s, *f, p.at, p.t_s, f->along, p, way);
  }
  if (f->head == kStrandNone) {
    f->head = push_node(s, n);
  } else {
    n.serial = f->head;
    node_of(s, f->head) = n;
    s.moved.push_back(f->head);
  }
  return true;
}

void end_strand(Strands& s, uint32_t id) {
  if (Strands::Flying* f = flying_of(s, id)) *f = {};
}

void lay_line(Strands& s, const StrandLook& look, uint32_t seed, const StrandPoint& a,
              const StrandPoint& b) {
  if (s.added == 0) s.epoch = a.t_s;
  Strands::Flying f;
  f.look = static_cast<uint32_t>(&look - strand_looks().data());
  f.seed = seed;
  for (int k = 0; k < 3; ++k) f.at[k] = a.at[k];
  f.t_s = a.t_s;
  float way[3] = {0, 0, 0};
  f.held = push_node(s, make_node(s, f, a.at, a.t_s, 0, a, way));
  // A long line's nodes stand further apart rather than fill the ring.
  double l = 0;
  for (int k = 0; k < 3; ++k) l += (b.at[k] - a.at[k]) * (b.at[k] - a.at[k]);
  l = std::sqrt(l);
  walk_to(s, f, b, std::max(look.spacing_m, static_cast<float>(l / 64)), way);
  push_node(s, make_node(s, f, b.at, b.t_s, l, b, way));
}

void gust(Strands& s, const double at[3], double t_s, float reach_m, float push_m) {
  if (s.added == 0) return;
  Strands::Gust& g = s.gusts[s.gust++ % kStrandGusts];
  for (int k = 0; k < 3; ++k) g.at[k] = static_cast<float>(at[k]);
  g.t = static_cast<float>(t_s - s.epoch);
  g.reach = reach_m;
  g.push = push_m;
}

void clear_strands(Strands& s) {
  s.added = s.sent = s.from = s.wet_until = 0;
  s.moved.clear();
  for (Strands::Flying& f : s.flying) f = {};
  for (Strands::Gust& g : s.gusts) g = {};
}

bool strands_live(const Strands& s) { return s.from < s.added; }

void prepare_strands(gpu::Device& device, Strands& s, const FrameView& view) {
  const uint32_t cap = s.settings.capacity;
  if (s.added == 0) return;
  if (view.time_s - s.epoch > kEpochS) {
    const auto by = static_cast<float>(view.time_s - s.epoch);
    for (GpuStrandNode& n : s.ring) n.born -= by;
    for (Strands::Gust& g : s.gusts) g.t -= by;
    s.epoch = view.time_s;
    s.sent = s.added - std::min(s.added, cap);
  }
  s.now = static_cast<float>(view.time_s - s.epoch);
  const uint32_t oldest = s.added - std::min(s.added, cap);
  for (const uint32_t serial : s.moved) {
    if (serial < s.sent && serial >= oldest) {
      device.queue.WriteBuffer(s.list, uint64_t{serial % cap} * sizeof(GpuStrandNode),
                               &node_of(s, serial), sizeof(GpuStrandNode));
    }
  }
  s.moved.clear();
  s.sent = std::max(s.sent, oldest);
  while (s.sent < s.added) {
    const uint32_t first = s.sent % cap;
    const uint32_t n = std::min(s.added - s.sent, cap - first);
    device.queue.WriteBuffer(s.list, uint64_t{first} * sizeof(GpuStrandNode), &s.ring[first],
                             core::to_size(uint64_t{n} * sizeof(GpuStrandNode)));
    s.sent += n;
  }
  // The oldest node still seen: every node before it is older than its look lives.
  s.from = std::max(s.from, oldest);
  while (s.from < s.added) {
    const GpuStrandNode& n = node_of(s, s.from);
    if (s.now - n.born <= strand_looks()[n.kind & 255u].life_s) break;
    ++s.from;
  }
  GpuParams p{};
  p.now = s.now;
  p.pixel = static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(s.height, 1u));
  for (int k = 0; k < kStrandGusts; ++k) p.gusts[k] = s.gusts[k];
  p.lit = static_cast<float>(gas_rows(view.gas, p.lights));
  device.queue.WriteBuffer(s.params, 0, &p, offsetof(GpuParams, looks));
}

void draw_strands(const Strands& s, const gpu::PipelineSet& pipelines, OverPass& over,
                  const wgpu::BindGroup& frame) {
  if (!strands_live(s)) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, s.group);
  const auto run = [&](uint32_t verts, uint32_t from, uint32_t to) {
    while (from < to) {
      const uint32_t first = from % s.settings.capacity;
      const uint32_t n = std::min(to - from, s.settings.capacity - first);
      pass.Draw(verts, n, 0, first);
      ++over.rec.current().draws;
      from += n;
    }
  };
  if (s.wet_until > s.from) {
    pass.SetPipeline(pipelines.render(s.bubbles));
    run(kBubbleVerts, s.from, s.wet_until);
  }
  pass.SetPipeline(pipelines.render(s.gas));
  run(kGasVerts, s.from, s.added);
  // The fizz of every fuse still laid, one draw each: there are never many.
  bool set = false;
  for (const Strands::Flying& f : s.flying) {
    if (f.id == 0 || f.head == kStrandNone || strand_looks()[f.look].fizz == 0) continue;
    if (!set) pass.SetPipeline(pipelines.render(s.bubbles));
    set = true;
    const uint32_t sparks = std::min(strand_looks()[f.look].fizz, kStrandFizz);
    pass.Draw(6 * (sparks + 1), 1, kBubbleVerts, f.head % s.settings.capacity);
    ++over.rec.current().draws;
  }
}

}  // namespace ge::render
