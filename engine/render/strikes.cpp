// The strikes' ring, its upload, and the three pipelines.
//
// ge:summary The strikes' ring and pipelines: add, upload what is new, draw craters and pieces
// ge:keywords render strikes ring upload pipelines craters nails chips sparks create_strikes
// ge:skill render
// ge:test tests/render_strike_test.cpp
#include "render/strikes.hpp"

#include <algorithm>
#include <cmath>

#include "core/size.hpp"
#include "render/blackbody.hpp"
#include "render/strikes.wgsl.hpp"
#include "render/strikes_flying.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

// strike_common.wgsl's StrikeClock before its table.
struct GpuClock {
  float now, pixel, pad[2];
};

constexpr uint32_t kMarkVerts = 36;
constexpr uint32_t kNailVerts = 6 * 6 * 4;  // six sides: the shaft, the head's under, side and cap
// strikes_flying.wgsl's run: eight puffs, six lumps of eight faces, twenty crumbs, the sparks.
constexpr uint32_t kFlyVerts = 8 * 6 + 6 * 24 + 20 * 6 + kStrikeSparks * 6;
// The clock starts again past this, so a float still holds a hit's age to a tenth of a millisecond.
constexpr double kEpochS = 900;

// Draws `verts` for the ring's records `from`..`to` (counted from the first ever added): one draw,
// or two where the run wraps.
void draw_run(wgpu::RenderPassEncoder& pass, FrameRecorder& rec, uint32_t verts, uint64_t from,
              uint64_t to, uint32_t capacity) {
  while (from < to) {
    const auto first = static_cast<uint32_t>(from % capacity);
    const auto n = static_cast<uint32_t>(std::min<uint64_t>(to - from, capacity - first));
    pass.Draw(verts, n, 0, first);
    ++rec.current().draws;
    from += n;
  }
}

// How many unseen records a run draws through before another draw is cheaper.
constexpr uint64_t kRunGap = 8;

void see(std::vector<StrikeRun>& runs, uint64_t at) {
  if (!runs.empty() && at - runs.back().to <= kRunGap) {
    runs.back().to = at + 1;
  } else {
    runs.push_back({at, at + 1});
  }
}

}  // namespace

void create_strikes(gpu::Device& device, gpu::PipelineSet& pipelines, Strikes& s,
                    const wgpu::BindGroupLayout& frame, const StrikeSettings& settings) {
  s.settings = settings;
  s.settings.capacity = std::max(settings.capacity, 1u);
  s.ring.assign(s.settings.capacity, GpuStrike{});
  s.recut.reserve(s.settings.capacity);
  s.marks_seen.reserve(s.settings.capacity / kRunGap + 1);
  s.nails_seen.reserve(s.settings.capacity / kRunGap + 1);
  float table[kBlackbodyRows][4];
  blackbody_table(table);
  s.params = make_buffer(device, "strikes.clock", sizeof(GpuClock) + sizeof table,
                         BU::Uniform | BU::CopyDst);
  device.queue.WriteBuffer(s.params, sizeof(GpuClock), table, sizeof table);
  s.list = make_buffer(device, "strikes.ring", uint64_t{s.settings.capacity} * sizeof(GpuStrike),
                       BU::Storage | BU::CopyDst);
  s.layout = make_layout(device, "strikes", {Slot::uniform, Slot::storage_read, Slot::depth},
                         wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);

  const wgpu::ShaderModule marks = gpu::create_shader(device, wgsl::strikes, "strikes");
  const wgpu::ShaderModule flying =
      gpu::create_shader(device, wgsl::strikes_flying, "strikes_flying");
  const auto make = [&](const char* label, const wgpu::ShaderModule& m, const char* vs,
                        const char* fs, const wgpu::BlendState& blend, bool reactive,
                        wgpu::CompareFunction compare, wgpu::CullMode cull) {
    wgpu::BlendState most{};
    most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
    most.alpha = most.color;
    wgpu::ColorTargetState colours[2]{};
    colours[0].format = kHdrFormat;
    colours[0].blend = &blend;
    colours[1].format = kMotionFormat;
    colours[1].blend = &most;
    colours[1].writeMask = reactive ? wgpu::ColorWriteMask::Blue : wgpu::ColorWriteMask::None;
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
    desc.primitive.cullMode = cull;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    return pipelines.add_render(device, desc);
  };
  // The picture times the crater's alpha (it may pass 1: a lip catching the light), plus its own.
  wgpu::BlendState times{};
  times.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::SrcAlpha};
  times.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = times.alpha;
  // The box's near faces where nothing stands before them: the marks of the rooms behind the wall
  // are thrown out by the depth test. The depth behind them places the crater. The view is
  // left-handed, so on the screen the near faces wind clockwise: culling fronts keeps them.
  s.marks = make("strikes.marks", marks, "vs_mark", "fs_mark", times, false,
                 wgpu::CompareFunction::Greater, wgpu::CullMode::Front);
  s.nails = make("strikes.nails", flying, "vs_nail", "fs_nail", over, false,
                 wgpu::CompareFunction::Greater, wgpu::CullMode::None);
  s.flying = make("strikes.flying", flying, "vs_flying", "fs_flying", over, true,
                  wgpu::CompareFunction::Greater, wgpu::CullMode::None);
}

void bind_strike_targets(gpu::Device& device, Strikes& s, const FrameTargets& targets) {
  s.width = targets.width;
  s.height = targets.height;
  s.group = make_group(device, "strikes", s.layout, {s.params, s.list, targets.depth_view});
}

void add_strike(Strikes& s, const Strike& hit) {
  if (s.added == 0) s.epoch = hit.born_s;
  const auto at = static_cast<size_t>(s.added % s.settings.capacity);
  GpuStrike g = strike_record(hit, s.epoch);
  if ((g.kind & kStrikeCut) != 0) {
    const uint64_t oldest = s.added - std::min<uint64_t>(s.added, s.settings.capacity - 1);
    for (uint64_t k = s.added; k-- > oldest;) {
      GpuStrike& mark = s.ring[core::to_size(k % s.settings.capacity)];
      if (!strike_same_cut(mark, g)) continue;
      mark.glow[0] = g.born;
      mark.glow[1] += 1;
      g.kind |= kStrikeCutHeld;
      if (k < s.sent && s.recut.size() < s.recut.capacity()) s.recut.push_back(k);
      break;
    }
  }
  s.ring[at] = g;
  ++s.added;
}

void clear_strikes(Strikes& s) {
  s.added = s.sent = s.flying_from = 0;
  s.recut.clear();
  s.live = 0;
}

void prepare_strikes(gpu::Device& device, Strikes& s, const FrameView& view) {
  const uint32_t cap = s.settings.capacity;
  s.now_s = view.time_s;
  s.live = static_cast<uint32_t>(std::min<uint64_t>(s.added, cap));
  s.marks_seen.clear();
  s.nails_seen.clear();
  if (s.live == 0) return;
  if (s.now_s - s.epoch > kEpochS) {
    // The one walk of the ring, once in a quarter of an hour: every hit's birth on the new clock.
    const auto by = static_cast<float>(s.now_s - s.epoch);
    for (GpuStrike& g : s.ring) {
      g.born -= by;
      if ((g.kind & kStrikeCut) != 0) g.glow[0] -= by;
    }
    s.epoch = s.now_s;
    s.sent = s.added - s.live;
  }
  const auto now = static_cast<float>(s.now_s - s.epoch);
  const uint64_t oldest = s.added - s.live;
  for (const uint64_t k : s.recut) {
    if (k < oldest || k >= s.sent) continue;
    const uint64_t slot = k % cap;
    device.queue.WriteBuffer(s.list, slot * sizeof(GpuStrike), &s.ring[core::to_size(slot)],
                             sizeof(GpuStrike));
  }
  s.recut.clear();
  s.sent = std::max(s.sent, oldest);
  while (s.sent < s.added) {
    const uint64_t first = s.sent % cap;
    const uint64_t n = std::min<uint64_t>(s.added - s.sent, cap - first);
    device.queue.WriteBuffer(s.list, first * sizeof(GpuStrike), &s.ring[core::to_size(first)],
                             core::to_size(n * sizeof(GpuStrike)));
    s.sent += n;
  }
  s.flying_from = std::max(s.flying_from, oldest);
  while (s.flying_from < s.added) {
    const GpuStrike& g = s.ring[core::to_size(s.flying_from % cap)];
    if (now - g.born <= g.over) break;
    ++s.flying_from;
  }
  GpuClock c{};
  c.now = now;
  c.pixel = static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(s.height, 1u));
  device.queue.WriteBuffer(s.params, 0, &c, sizeof c);
  const CameraMatrices camera =
      camera_matrices(view, static_cast<double>(s.width) / std::max(s.height, 1u));
  for (uint64_t at = oldest; at < s.added; ++at) {
    const GpuStrike& g = s.ring[core::to_size(at % cap)];
    if (strike_in_view(g, camera, view.eye, c.pixel)) see(s.marks_seen, at);
    if (strike_nail_in_view(g, camera, view.eye)) see(s.nails_seen, at);
  }
}

void draw_strike_marks(const Strikes& s, const gpu::PipelineSet& pipelines, OverPass& over,
                       const wgpu::BindGroup& frame) {
  if (s.live == 0 || s.marks_seen.empty()) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetPipeline(pipelines.render(s.marks));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, s.group);
  for (const StrikeRun& r : s.marks_seen)
    draw_run(pass, over.rec, kMarkVerts, r.from, r.to, s.settings.capacity);
}

void draw_strike_flying(const Strikes& s, const gpu::PipelineSet& pipelines, OverPass& over,
                        const wgpu::BindGroup& frame) {
  if (s.live == 0 || (s.nails_seen.empty() && s.flying_from >= s.added)) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, s.group);
  if (!s.nails_seen.empty()) {
    pass.SetPipeline(pipelines.render(s.nails));
    for (const StrikeRun& r : s.nails_seen)
      draw_run(pass, over.rec, kNailVerts, r.from, r.to, s.settings.capacity);
  }
  if (s.flying_from < s.added) {
    pass.SetPipeline(pipelines.render(s.flying));
    draw_run(pass, over.rec, kFlyVerts, s.flying_from, s.added, s.settings.capacity);
  }
}

}  // namespace ge::render
