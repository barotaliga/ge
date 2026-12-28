// The powers' bodies staged, their four pipelines and the pass that draws them.
//
// ge:summary The powers' bodies staged with their smooth normals and rest poses, and their pass
// ge:keywords powerup power-skins add_power encode_powers weld smooth-normals rest-pose
// ge:keywords cuts lash mote
// ge:skill shooter render
// ge:test tests/shooter_power_skins_test.cpp
#include "shooter/app/power_skins.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

#include "render/haze_copy.wgsl.hpp"
#include "shooter/app/power_room.wgsl.hpp"
#include "shooter/app/power_skins.wgsl.hpp"

namespace ge::shooter::app {
namespace {

using BU = wgpu::BufferUsage;
namespace gr = ge::render;
using gr::Slot;

// How a kind is drawn: its layers that hide and those that let through, its arcs, its specks (four
// an instance), and the size of its pieces as a share of the body's radius.
struct KindDraw {
  uint32_t solid, sheer, lashes, motes;
  float cell;
  uint32_t spikes = 0;      // needles or crystals that stand up off it
  uint32_t wings = 0;       // from its shoulders
  uint32_t horns = 0;       // on a carrier's head
  uint32_t sigil = 0;       // a sign on the floor under it
  uint32_t sheer_from = 0;  // the first of the layers that let through, by its instance
  bool mirrors = false;     // it shows the room (power_skins.wgsl's room_along)
};
constexpr std::array<KindDraw, size_t(PowerKind::count)> kKinds{{
    {.solid = 0, .sheer = 0, .lashes = 0, .motes = 0, .cell = 1},
    {.solid = 2, .sheer = 0, .lashes = 12, .motes = 10, .cell = 0.44f},  // strength
    {.solid = 1,
     .sheer = 0,
     .lashes = 0,
     .motes = 12,
     .cell = 0.4f,
     .spikes = 1,
     .mirrors = true},                                                                  // ward
    {.solid = 1, .sheer = 0, .lashes = 0, .motes = 6, .cell = 0.4f},                    // veil
    {.solid = 1, .sheer = 9, .lashes = 0, .motes = 12, .cell = 0.6f, .sheer_from = 1},  // haste
    {.solid = 1, .sheer = 0, .lashes = 0, .motes = 10, .cell = 0.4f, .mirrors = true},  // mend
    {.solid = 1, .sheer = 0, .lashes = 0, .motes = 14, .cell = 0.4f, .wings = 1},       // flight
    {.solid = 0, .sheer = 1, .lashes = 0, .motes = 6, .cell = 0.4f, .mirrors = true},   // film
    {.solid = 1,
     .sheer = 0,
     .lashes = 0,
     .motes = 8,
     .cell = 0.4f,
     .spikes = 1,
     .mirrors = true},  // guard
    {.solid = 1,
     .sheer = 7,
     .lashes = 0,
     .motes = 16,
     .cell = 0.3f,
     .horns = 1,
     .sigil = 1,
     .sheer_from = 1},  // pact
}};
constexpr float kLeastCellM = 0.045f, kMostCellM = 0.17f;
constexpr float kHeldCellM = 0.05f;  // of a weapon in the viewer's own hands
constexpr float kCutsACell = 3;      // a cut triangle's side goes into a piece this many times
constexpr float kLeastCutPx = 4;     // and is no shorter than this on the screen
constexpr uint32_t kMostCutTriangles = 24 * 1024;      // of one body,
constexpr uint32_t kMostLayeredTriangles = 48 * 1024;  // and of all its layers
constexpr float kFarPx = 5;  // a body smaller than this shows no arcs nor specks
constexpr double kRestKeptS = 3;
constexpr uint32_t kHornVerts = 2 * 14 * 7 * 6;  // power_hell.wgsl's kHornSteps, kHornSides
constexpr uint32_t kSpikeVerts =
    220 * 7 * 5 * 6;              // power_fluid.wgsl's kSpikes, their sides and steps
constexpr float kNoHead = -1e9f;  // power_skins.wgsl's has_head
constexpr uint32_t kWingVerts = 2 * 26 * 5 * 6;  // power_wings.wgsl's kFeathers, kFeatherCuts
constexpr uint32_t kLashVerts = 20 * 6;          // power_skins.wgsl's kLashCuts
constexpr uint32_t kMoteVerts = 4 * 6;

struct GpuParams {
  float time, pixel, held_near, pad;
};

uint32_t pack_oct(const float n[3]) {
  const float sum = std::max(std::abs(n[0]) + std::abs(n[1]) + std::abs(n[2]), 1e-12f);
  float x = n[0] / sum, y = n[1] / sum;
  if (n[2] < 0) {
    const float ox = x;
    x = (1 - std::abs(y)) * (ox >= 0 ? 1.0f : -1.0f);
    y = (1 - std::abs(ox)) * (y >= 0 ? 1.0f : -1.0f);
  }
  const auto s16 = [](float v) {
    return uint32_t(uint16_t(int16_t(std::lround(std::clamp(v, -1.0f, 1.0f) * 32767))));
  };
  return s16(x) | (s16(y) << 16);
}

// The points of `rest` that are one point share a number: `out` one a point, the count returned.
uint32_t weld(std::span<const float> rest, std::vector<uint32_t>& out) {
  thread_local std::vector<uint32_t> table;
  const size_t points = rest.size() / 3;
  const size_t size = std::bit_ceil(points * 2 + 1);
  table.assign(size, 0);  // a point's index + 1
  out.resize(points);
  uint32_t count = 0;
  for (size_t i = 0; i < points; ++i) {
    std::array<int32_t, 3> q;
    for (size_t k = 0; k < 3; ++k) q[k] = int32_t(std::lround(rest[i * 3 + k] * 2000));
    uint32_t h =
        uint32_t(q[0]) * 73856093u ^ uint32_t(q[1]) * 19349663u ^ uint32_t(q[2]) * 83492791u;
    h ^= h >> 15;
    for (size_t at = h & (size - 1);; at = (at + 1) & (size - 1)) {
      if (table[at] == 0) {
        table[at] = uint32_t(i) + 1;
        out[i] = count++;
        break;
      }
      const size_t j = table[at] - 1;
      if (std::lround(rest[j * 3] * 2000) == q[0] && std::lround(rest[j * 3 + 1] * 2000) == q[1] &&
          std::lround(rest[j * 3 + 2] * 2000) == q[2]) {
        out[i] = out[j];
        break;
      }
    }
  }
  return count;
}

uint32_t add_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines, const PowerSkins& p,
                      const wgpu::BindGroupLayout& frame, const wgpu::ShaderModule& module,
                      const char* label, const char* vs, const char* fs, bool solid) {
  wgpu::BlendState over{}, most{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = gr::kHdrFormat;
  colours[0].blend = &over;
  colours[1].format = gr::kMotionFormat;
  colours[1].blend = &most;
  colours[1].writeMask = wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = fs;
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = gr::kDepthFormat;
  depth.depthWriteEnabled = solid;
  depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed-z: nearer is greater
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = label;
  desc.layout = gr::make_pipeline_layout(device, label, {frame, p.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = vs;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

// A pass that writes the whole of its target off one picture.
uint32_t add_copy(gpu::Device& device, gpu::PipelineSet& pipelines, const PowerSkins& p,
                  const char* label, std::string_view source, const char* vs, const char* fs) {
  const wgpu::ShaderModule module = gpu::create_shader(device, source, label);
  wgpu::ColorTargetState colour{};
  colour.format = gr::kHdrFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = fs;
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = label;
  desc.layout = gr::make_pipeline_layout(device, label, {p.copy_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = vs;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

// The top of a carrier's head: the middle of what is highest of him close to his own middle, so a
// weapon he swings over it is not taken for one.
void find_head(std::span<const float> at, const PowerBody& body, double top,
               const gr::FrameView& view, GpuPowerBody& g) {
  constexpr double kNearM = 0.26, kDeepM = 0.14;
  double high = -1e30;
  const auto near = [&](size_t i) {
    return std::hypot(double(at[i]) - body.middle[0], double(at[i + 2]) - body.middle[1]) < kNearM;
  };
  for (size_t i = 0; i < at.size(); i += 3)
    if (near(i)) high = std::max(high, double(at[i + 1]));
  if (high < top - 0.6) return;  // bent double, or lying
  double sum[3] = {0, 0, 0};
  int n = 0;
  for (size_t i = 0; i < at.size(); i += 3) {
    if (!near(i) || double(at[i + 1]) < high - kDeepM) continue;
    for (size_t k = 0; k < 3; ++k) sum[k] += double(at[i + k]);
    ++n;
  }
  g.head[0] = float(sum[0] / n - view.eye[0]);
  g.head[1] = float(high - kDeepM * 0.6 - view.eye[1]);
  g.head[2] = float(sum[2] / n - view.eye[2]);
}

const KindDraw& drawn_as(const GpuPowerBody& b) { return kKinds[b.kind]; }

}  // namespace

void create_powers(gpu::Device& device, gpu::PipelineSet& pipelines, PowerSkins& p,
                   const wgpu::BindGroupLayout& frame) {
  p.verts.reserve(kMaxPowerVerts);
  p.bodies.reserve(kMaxPowerBodies);
  p.params = gr::make_buffer(device, "powers.params", sizeof(GpuParams), BU::Uniform | BU::CopyDst);
  p.body_list = gr::make_buffer(device, "powers.bodies", kMaxPowerBodies * sizeof(GpuPowerBody),
                                BU::Storage | BU::CopyDst);
  p.vert_list =
      gr::make_buffer(device, "powers.verts", uint64_t{kMaxPowerVerts} * sizeof(GpuPowerVert),
                      BU::Storage | BU::CopyDst);
  p.copy_layout =
      gr::make_layout(device, "powers.copy", {Slot::texture}, wgpu::ShaderStage::Fragment);
  p.p_copy = add_copy(device, pipelines, p, "powers.copy", wgsl::haze_copy, "copy_vs", "copy_fs");
  p.p_room = add_copy(device, pipelines, p, "powers.room", wgsl::power_room, "room_vs", "room_fs");
  p.layout = gr::make_layout(
      device, "powers",
      {Slot::uniform, Slot::storage_read, Slot::storage_verts, Slot::texture, Slot::texture},
      wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule m = gpu::create_shader(device, wgsl::power_skins, "power_skins");
  p.p_solid =
      add_pipeline(device, pipelines, p, frame, m, "powers.solid", "vs_skin", "fs_solid", true);
  p.p_spikes =
      add_pipeline(device, pipelines, p, frame, m, "powers.spikes", "vs_spikes", "fs_solid", true);
  p.p_horns =
      add_pipeline(device, pipelines, p, frame, m, "powers.horns", "vs_horns", "fs_solid", true);
  p.p_sigil =
      add_pipeline(device, pipelines, p, frame, m, "powers.sigil", "vs_sigil", "fs_sigil", false);
  p.p_sheer =
      add_pipeline(device, pipelines, p, frame, m, "powers.sheer", "vs_skin", "fs_sheer", false);
  p.p_wings =
      add_pipeline(device, pipelines, p, frame, m, "powers.wings", "vs_wings", "fs_wings", false);
  p.p_lash =
      add_pipeline(device, pipelines, p, frame, m, "powers.lash", "vs_lash", "fs_lash", false);
  p.p_mote =
      add_pipeline(device, pipelines, p, frame, m, "powers.mote", "vs_mote", "fs_mote", false);
}

void bind_power_targets(gpu::Device& device, PowerSkins& p, const gr::FrameTargets& targets) {
  p.under =
      gr::make_texture(device, "powers.under", targets.width, targets.height, 1, gr::kHdrFormat,
                       wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  p.under_view = p.under.CreateView();
  p.room = gr::make_texture(
      device, "powers.room", std::max(targets.width / 16, 1u), std::max(targets.height / 16, 1u), 1,
      gr::kHdrFormat, wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  p.room_view = p.room.CreateView();
  p.copy_group = gr::make_group(device, "powers.copy", p.copy_layout, {targets.hdr_view});
  p.room_group = gr::make_group(device, "powers.room", p.copy_layout, {p.under_view});
  p.group = gr::make_group(device, "powers", p.layout,
                           {p.params, p.body_list, p.vert_list, p.under_view, p.room_view});
}

void begin_powers(PowerSkins& p, const gr::FrameView& view, uint32_t target_height) {
  p.verts.clear();
  p.bodies.clear();
  p.dropped = 0;
  p.pixel = static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(target_height, 1u));
  std::erase_if(p.rests, [&](const auto& kv) {
    return std::abs(view.time_s - kv.second.seen_s) > kRestKeptS;
  });
}

bool add_power(PowerSkins& p, const PowerBody& body, std::span<const float> at,
               std::span<const float> local, const gr::FrameView& view) {
  const size_t points = at.size() / 9 * 3;
  if (body.tint.kind == PowerKind::none || body.tint.kind >= PowerKind::count || body.amount <= 0 ||
      points == 0 || local.size() < points * 3)
    return false;
  if (p.bodies.size() >= kMaxPowerBodies || p.verts.size() + points > kMaxPowerVerts) {
    ++p.dropped;
    return false;
  }
  PowerSkins::Rest& kept = p.rests[body.id];
  if (kept.points.size() != points * 3) {
    kept.points.assign(local.begin(), local.begin() + long(points * 3));
    kept.shared = weld(kept.points, kept.one);
  }
  kept.seen_s = view.time_s;
  const std::span<const float> rest = kept.points;

  const std::span<const uint32_t> one = kept.one;
  thread_local std::vector<std::array<float, 3>> normals;
  normals.assign(kept.shared, {0, 0, 0});
  double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
  double edges = 0;
  for (size_t t = 0; t < points; t += 3) {
    const float* a = &at[t * 3];
    const float *b = a + 3, *c = a + 6;
    const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2],
                        u[0] * v[1] - u[1] * v[0]};
    edges += std::sqrt(double(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]));
    for (size_t k = 0; k < 3; ++k)
      for (size_t x = 0; x < 3; ++x) normals[one[t + k]][x] += n[x];
    for (size_t k = 0; k < 9; ++k) {
      lo[k % 3] = std::min(lo[k % 3], double(a[k]));
      hi[k % 3] = std::max(hi[k % 3], double(a[k]));
    }
  }
  GpuPowerBody g{};
  double centre[3], r2 = 0;
  for (size_t k = 0; k < 3; ++k) {
    centre[k] = 0.5 * (lo[k] + hi[k]);
    g.centre[k] = float(centre[k] - view.eye[k]);
    g.rgb[k] = body.tint.rgb[k];
    g.hot[k] = body.tint.hot[k];
    g.going[k] = body.going[k];
  }
  // Which way the triangles wind is each format's own: outward is away from the middle.
  double outward = 0;
  for (size_t i = 0; i < points; ++i) {
    const std::array<float, 3>& n = normals[one[i]];
    double d2 = 0;
    for (size_t k = 0; k < 3; ++k) {
      const double from = double(at[i * 3 + k]) - centre[k];
      outward += from * double(n[k]);
      d2 += from * from;
    }
    r2 = std::max(r2, d2);
  }
  const float turn = outward < 0 ? -1.0f : 1.0f;
  const uint32_t first = uint32_t(p.verts.size());
  for (size_t from = 0; from < points; ++from) {
    // Every body's faces wind the one way the pipelines take for the front.
    const size_t corner = from % 3, i = turn > 0 && corner != 0 ? from - 2 * corner + 3 : from;
    GpuPowerVert v{};
    float n[3];
    for (size_t k = 0; k < 3; ++k) {
      v.pos[k] = float(double(at[i * 3 + k]) - view.eye[k]);
      v.rest[k] = rest[i * 3 + k];
      n[k] = normals[one[i]][k] * turn;
    }
    v.normal = pack_oct(n);
    p.verts.push_back(v);
  }
  const KindDraw& kind = kKinds[size_t(body.tint.kind)];
  g.radius = std::max(float(std::sqrt(r2)), 0.02f);
  g.kind = uint32_t(body.tint.kind);
  g.amount = std::min(body.amount, 1.0f);
  g.feet = float(body.feet - view.eye[1]);
  g.first = first / 3;
  g.count = uint32_t(points / 3);
  g.seed = uint32_t(body.id) * 2654435761u >> 8;
  g.cell = body.held ? kHeldCellM : std::clamp(g.radius * kind.cell, kLeastCellM, kMostCellM);
  g.age = body.age_s;
  g.worn = body.held ? 2.0f : body.worn ? 1.0f : 0.0f;
  g.keys = body.keys;
  g.face = body.face;
  g.head[1] = kNoHead;
  if (body.head && !body.held) find_head(at.first(points * 3), body, hi[1], view, g);
  const double dist =
      std::max(std::sqrt(double(g.centre[0] * g.centre[0] + g.centre[1] * g.centre[1] +
                                g.centre[2] * g.centre[2])),
               0.1);
  const size_t triangles = points / 3;
  const double edge = edges / double(triangles);
  double cuts = std::ceil(edge * double(kCutsACell) / double(g.cell));
  cuts = std::min(cuts, std::ceil(edge / (dist * double(p.pixel) * double(kLeastCutPx))));
  const double most =
      std::min(kMostCutTriangles, kMostLayeredTriangles / (kind.solid + kind.sheer));
  cuts = std::min(cuts, std::sqrt(most / double(g.count)));
  g.cuts = uint32_t(std::clamp(cuts, 1.0, double(kMaxPowerCuts)));
  p.bodies.push_back(g);
  return true;
}

void prepare_powers(gpu::Device& device, PowerSkins& p, const gr::FrameView& view) {
  if (p.bodies.empty()) return;
  const GpuParams g{float(std::fmod(view.time_s, 4096.0)), p.pixel, p.held_near, 0};
  device.queue.WriteBuffer(p.params, 0, &g, sizeof g);
  device.queue.WriteBuffer(p.body_list, 0, p.bodies.data(), p.bodies.size() * sizeof(GpuPowerBody));
  device.queue.WriteBuffer(p.vert_list, 0, p.verts.data(), p.verts.size() * sizeof(GpuPowerVert));
}

void encode_powers(const PowerSkins& p, const gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                   wgpu::CommandEncoder& encoder, const gr::FrameTargets& targets,
                   const wgpu::BindGroup& frame, bool late) {
  const auto held = [](const GpuPowerBody& b) { return b.worn > 1.5f; };
  const auto in_late = [&](const GpuPowerBody& b) { return p.held_late && held(b); };
  const auto mine = [&](const GpuPowerBody& b) { return in_late(b) == late; };
  // The room is shrunk once a frame, by the first of the two that shows it.
  const auto mirrors = [&](const GpuPowerBody& b) { return drawn_as(b).mirrors; };
  const bool room =
      std::ranges::any_of(p.bodies, [&](const GpuPowerBody& b) { return mine(b) && mirrors(b); }) &&
      !(late && std::ranges::any_of(p.bodies,
                                    [&](const GpuPowerBody& b) { return !mine(b) && mirrors(b); }));
  const char* const names[3] = {late ? "powers.held_copy" : "powers.copy",
                                late ? "powers.held_room" : "powers.room",
                                late ? "powers.held" : "powers"};
  if (std::ranges::none_of(p.bodies, mine)) {
    for (const char* name : names) rec.idle(encoder, name);
    return;
  }
  const auto copy = [&](const wgpu::TextureView& to, const wgpu::BindGroup& of, uint32_t pipeline,
                        const char* name) {
    wgpu::RenderPassColorAttachment colour{};
    colour.view = to;
    colour.loadOp = wgpu::LoadOp::Clear;
    colour.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &colour;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
    pass.SetPipeline(pipelines.render(pipeline));
    pass.SetBindGroup(0, of);
    pass.Draw(3);
    ++rec.current().draws;
    pass.End();
  };
  copy(p.under_view, p.copy_group, p.p_copy, names[0]);
  if (room)
    copy(p.room_view, p.room_group, p.p_room, names[1]);
  else
    rec.idle(encoder, names[1]);
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = targets.hdr_view;
  colours[0].loadOp = wgpu::LoadOp::Load;
  colours[0].storeOp = wgpu::StoreOp::Store;
  colours[1].view = targets.motion_view;
  colours[1].loadOp = wgpu::LoadOp::Load;
  colours[1].storeOp = wgpu::StoreOp::Store;
  gr::motion_ops(colours[1], targets);
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, names[2]);
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, p.group);
  bool near_slice = false;
  const auto slice = [&](bool want) {
    if (want == near_slice) return;
    near_slice = want;
    pass.SetViewport(0, 0, float(targets.width), float(targets.height), want ? p.held_floor : 0, 1);
  };
  const auto each = [&](uint32_t pipeline, auto&& draw) {
    bool set = false;
    for (uint32_t i = 0; i < p.bodies.size(); ++i) {
      const GpuPowerBody& b = p.bodies[i];
      if (!mine(b)) continue;
      const auto [verts, instances, first] = draw(b, drawn_as(b));
      if (instances == 0) continue;
      if (!set) pass.SetPipeline(pipelines.render(pipeline));
      set = true;
      slice(held(b));
      pass.Draw(verts, instances, 0, i * kPowerInstances + first);
      ++rec.current().draws;
    }
  };
  using Count = std::array<uint32_t, 3>;
  const auto near_enough = [&](const GpuPowerBody& b) {
    const float d2 =
        b.centre[0] * b.centre[0] + b.centre[1] * b.centre[1] + b.centre[2] * b.centre[2];
    const float r = kFarPx * p.pixel;
    return b.radius * b.radius > d2 * r * r;
  };
  each(p.p_solid, [](const GpuPowerBody& b, const KindDraw& k) {
    return Count{b.count * b.cuts * b.cuts * 3, k.solid, 0};
  });
  each(p.p_spikes, [&](const GpuPowerBody& b, const KindDraw& k) {
    return Count{kSpikeVerts, near_enough(b) ? k.spikes : 0, 0};
  });
  each(p.p_horns, [&](const GpuPowerBody& b, const KindDraw& k) {
    return Count{kHornVerts, b.head[1] > kNoHead && near_enough(b) ? k.horns : 0, 0};
  });
  each(p.p_sigil, [&](const GpuPowerBody& b, const KindDraw& k) {
    return Count{6, near_enough(b) ? k.sigil : 0, 0};
  });
  each(p.p_sheer, [](const GpuPowerBody& b, const KindDraw& k) {
    return Count{b.count * b.cuts * b.cuts * 3, k.sheer, k.sheer_from};
  });
  each(p.p_wings, [&](const GpuPowerBody& b, const KindDraw& k) {
    return Count{kWingVerts, b.worn < 1.5f && near_enough(b) ? k.wings : 0, 0};
  });
  each(p.p_lash, [&](const GpuPowerBody& b, const KindDraw& k) {
    return Count{kLashVerts, near_enough(b) ? k.lashes : 0, 0};
  });
  each(p.p_mote, [&](const GpuPowerBody& b, const KindDraw& k) {
    return Count{kMoteVerts, near_enough(b) ? k.motes : 0, 0};
  });
  pass.End();
}

}  // namespace ge::shooter::app
