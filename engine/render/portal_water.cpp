// A teleporter's water on the GPU (portal_water.hpp): which portals are stepped and drawn, their
// fields and drops uploaded, what goes through them, the copy and the two draws.
//
// ge:summary A teleporter's water on the GPU: pools stepped, fields uploaded, shots, the draws
// ge:keywords render portal teleporter water create_portal_water shoot_portals cross_portal pool
// ge:skill render water
// ge:test tests/render_portal_water_test.cpp
#include "render/portal_water.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/math.hpp"
#include "render/portal_copy.wgsl.hpp"
#include "render/portal_water.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
using core::Vec3;
using water::StandingDrop;

constexpr uint32_t kCells = water::kStandingCells;
constexpr uint32_t kStill = kMaxPortalWaters;  // the layer of the fields that lies flat
constexpr uint32_t kMaxDrops = 1536;
constexpr uint32_t kThreads = 64;  // texels a side of the threads' volume
constexpr uint32_t kThreadLevels = 5;
constexpr size_t kDropFloats = 16;
constexpr double kPi = 3.14159265358979323846;

struct Row {
  float hold[4], size[4];
  uint32_t cells[4];
  float front[4];  // w: a column's radius at its foot, 0 where the sheet is flat
  float axis[4];   // a column's middle, world m; w: its radius at the top
};
struct LookRow {
  float keep[4], thread[4], mote[4], who[4], more[4];
};

double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// A world point in a pool's own frame: along, up, out of the front.
// On a column: round it from the world's x, up, out of its side.
void in_frame(const glass::Sheet& s, const double at[3], double out[3]) {
  if (s.round[0] > 0) {
    const double x = at[0] - s.axis.x, z = at[2] - s.axis.z;
    out[0] = std::atan2(z, x) * s.half[0];
    out[1] = at[1] - s.axis.y;
    out[2] = std::sqrt(x * x + z * z) - s.half[0];
    return;
  }
  const Vec3 d{at[0] - s.middle.x, at[1] - s.middle.y, at[2] - s.middle.z};
  out[0] = dot(d, s.across);
  out[1] = dot(d, s.up);
  out[2] = dot(d, s.normal);
}
// A way through the sheet's place `place` (m along, up) there.
void way_in_frame(const glass::Sheet& s, const double place[2], const double way[3],
                  double out[3]) {
  if (s.round[0] > 0) {
    const double a = place[0] / s.half[0], c = std::cos(a), n = std::sin(a);
    out[0] = way[2] * c - way[0] * n;
    out[1] = way[1];
    out[2] = way[0] * c + way[2] * n;
    return;
  }
  const Vec3 d{way[0], way[1], way[2]};
  out[0] = dot(d, s.across);
  out[1] = dot(d, s.up);
  out[2] = dot(d, s.normal);
}

// A small number as a half float: 0 below 2^-14, for fields that lie well inside a half's range.
uint16_t half_of(float f) {
  const auto b = std::bit_cast<uint32_t>(f);
  const uint32_t sign = (b >> 16) & 0x8000u, size = b & 0x7fffffffu;
  const uint32_t kept = ((size + 0x1000u) >> 13) - 0x1c000u;
  return static_cast<uint16_t>(sign | (size < 0x38800000u ? 0u : kept));
}

// Where on the picture a face's water may lie, px, widened for what it bends in; false: nowhere.
void take_rect(const FrameUniforms& u, const glass::Sheet& s, double stands, double lo[2],
               double hi[2]) {
  const double wide = std::max(s.round[0], s.round[1]) + stands;
  for (int k = 0; k < 8; ++k) {
    const double a = (k & 1 ? 1 : -1) * (s.half[0] + 0.05),
                 b = (k & 2 ? 1 : -1) * (s.half[1] + 0.05);
    const double c = k & 4 ? stands : -s.thick - 0.05;
    double at[3] = {
        s.middle.x + s.across.x * a + s.up.x * b + s.normal.x * c - static_cast<double>(u.eye[0]),
        s.middle.y + s.across.y * a + s.up.y * b + s.normal.y * c - static_cast<double>(u.eye[1]),
        s.middle.z + s.across.z * a + s.up.z * b + s.normal.z * c - static_cast<double>(u.eye[2])};
    if (s.round[0] > 0) {
      at[0] = s.axis.x + (k & 1 ? wide : -wide) - static_cast<double>(u.eye[0]);
      at[1] = s.axis.y + b - static_cast<double>(u.eye[1]);
      at[2] = s.axis.z + (k & 4 ? wide : -wide) - static_cast<double>(u.eye[2]);
    }
    double clip[4];
    for (int r = 0; r < 4; ++r) {
      clip[r] = static_cast<double>(u.view_proj[12 + r]);
      for (int i = 0; i < 3; ++i) clip[r] += static_cast<double>(u.view_proj[i * 4 + r]) * at[i];
    }
    if (clip[3] < 0.05) {  // a corner beside or behind the eye: the whole picture
      lo[0] = lo[1] = -1;
      hi[0] = hi[1] = 1;
      return;
    }
    for (int i = 0; i < 2; ++i) {
      lo[i] = std::min(lo[i], clip[i] / clip[3]);
      hi[i] = std::max(hi[i], clip[i] / clip[3]);
    }
  }
}

void bind_water(gpu::Device& device, PortalWater& w) {
  w.group = make_group(device, "portal.water", w.layout,
                       {w.rows, w.look, w.drops, w.fields_view, w.threads_view, w.behind_view,
                        w.clamped, w.repeated});
}

void upload_field(gpu::Device& device, PortalWater& w, const water::StandingWater& s,
                  uint32_t layer) {
  water::standing_field(s, w.field);
  w.halves.resize(w.field.size());
  const float* from = w.field.data();
  uint16_t* to = w.halves.data();
  for (size_t i = 0, n = w.field.size(); i < n; ++i) to[i] = half_of(from[i]);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = w.fields;
  dst.origin = {0, 0, layer};
  wgpu::TexelCopyBufferLayout lay{};
  lay.bytesPerRow = static_cast<uint32_t>(s.nx) * 8;
  lay.rowsPerImage = static_cast<uint32_t>(s.ny);
  const wgpu::Extent3D size{static_cast<uint32_t>(s.nx), static_cast<uint32_t>(s.ny), 1};
  device.queue.WriteTexture(&dst, w.halves.data(), w.halves.size() * 2, &lay, &size);
}

void take_drops(PortalWater& w, const water::StandingWater& s, uint32_t row) {
  for (const StandingDrop& d : s.drops) {
    if (w.drop_count == kMaxDrops) return;
    const auto since = static_cast<float>(s.time + s.left - d.born);
    if (since >= d.life) continue;
    for (const auto& [v, last] :
         {std::pair{d.from, d.size}, std::pair{d.leaves, since}, std::pair{d.to, d.life},
          std::pair{d.lands, static_cast<float>(row)}}) {
      w.drop_rows.insert(w.drop_rows.end(), v, v + 3);
      w.drop_rows.push_back(last);
    }
    ++w.drop_count;
  }
}

void add_draws(gpu::Device& device, gpu::PipelineSet& pipelines, PortalWater& w,
               const Glass& glass) {
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::portal_water, "portal_water");
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[1].format = kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_sheet";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::GreaterEqual;  // reversed-z: nearer is greater
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "portal.sheet";
  desc.layout = make_pipeline_layout(
      device, "portal.water", {frame_layout(device, kFrameSurface), glass.pane_layout, w.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_sheet";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  w.p_sheet = pipelines.add_render(device, desc);
  desc.label = "portal.drops";
  desc.vertex.entryPoint = "vs_drop";
  fragment.entryPoint = "fs_drop";
  w.p_drop = pipelines.add_render(device, desc);
}

// A volume of half the side: each texel the mean of eight.
std::vector<uint8_t> halved(const std::vector<uint8_t>& from, uint32_t side) {
  const uint32_t to = side / 2;
  std::vector<uint8_t> out(size_t{4} * to * to * to);
  for (uint32_t i = 0; i < to * to * to; ++i) {
    const uint32_t at[3] = {i % to * 2, i / to % to * 2, i / (to * to) * 2};
    for (uint32_t k = 0; k < 4; ++k) {
      uint32_t sum = 4;
      for (uint32_t c = 0; c < 8; ++c)
        sum +=
            from[(((at[2] + (c >> 2)) * side + at[1] + ((c >> 1) & 1)) * side + at[0] + (c & 1)) *
                     size_t{4} +
                 k];
      out[size_t{i} * 4 + k] = static_cast<uint8_t>(sum / 8);
    }
  }
  return out;
}

wgpu::Texture threads_texture(gpu::Device& device) {
  wgpu::TextureDescriptor td{};
  td.label = "portal.threads";
  td.dimension = wgpu::TextureDimension::e3D;
  td.size = {kThreads, kThreads, kThreads};
  td.format = wgpu::TextureFormat::RGBA8Unorm;
  td.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  td.mipLevelCount = kThreadLevels;
  wgpu::Texture t = device.device.CreateTexture(&td);
  std::vector<uint8_t> px = portal_threads(kThreads);
  for (uint32_t level = 0, side = kThreads; level < kThreadLevels; ++level, side /= 2) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = t;
    dst.mipLevel = level;
    wgpu::TexelCopyBufferLayout lay{};
    lay.bytesPerRow = side * 4;
    lay.rowsPerImage = side;
    const wgpu::Extent3D size{side, side, side};
    device.queue.WriteTexture(&dst, px.data(), px.size(), &lay, &size);
    px = halved(px, side);
  }
  return t;
}

}  // namespace

void create_portal_water(gpu::Device& device, gpu::PipelineSet& pipelines, PortalWater& w,
                         const Glass& glass, const PortalSettings& settings) {
  w.settings = settings;
  w.layout =
      make_layout(device, "portal.water",
                  {Slot::storage_read, Slot::uniform, Slot::storage_verts, Slot::texture_array,
                   Slot::texture_3d, Slot::texture, Slot::sampler, Slot::sampler},
                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  w.copy_layout = make_layout(device, "portal.copy",
                              {Slot::uniform, Slot::texture, Slot::depth, Slot::store_2d},
                              wgpu::ShaderStage::Compute);
  w.rows_held = 2 * kMaxPortalWaters;
  w.rows = make_buffer(device, "portal.rows", w.rows_held * sizeof(Row), BU::Storage | BU::CopyDst);
  w.look = make_buffer(device, "portal.look", sizeof(LookRow), BU::Uniform | BU::CopyDst);
  w.drops = make_buffer(device, "portal.drops", size_t{kMaxDrops} * kDropFloats * 4,
                        BU::Storage | BU::CopyDst);
  w.corner = make_buffer(device, "portal.corner", 16, BU::Uniform | BU::CopyDst);
  const auto use = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  wgpu::TextureDescriptor td{};
  td.label = "portal.fields";
  td.size = {kCells, kCells, kStill + 1};
  td.format = wgpu::TextureFormat::RGBA16Float;
  td.usage = use;
  w.fields = device.device.CreateTexture(&td);
  wgpu::TextureViewDescriptor vd{};
  vd.dimension = wgpu::TextureViewDimension::e2DArray;
  w.fields_view = w.fields.CreateView(&vd);
  w.threads = threads_texture(device);
  w.threads_view = w.threads.CreateView();
  wgpu::SamplerDescriptor sd{};
  sd.label = "portal.clamped";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  w.clamped = device.device.CreateSampler(&sd);
  sd.label = "portal.repeated";
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  sd.addressModeU = sd.addressModeV = sd.addressModeW = wgpu::AddressMode::Repeat;
  w.repeated = device.device.CreateSampler(&sd);
  w.behind = make_texture(device, "portal.behind", 1, 1, 1, kHdrFormat,
                          wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding);
  w.behind_view = w.behind.CreateView();
  bind_water(device, w);
  add_draws(device, pipelines, w, glass);
  wgpu::ComputePipelineDescriptor cd{};
  cd.label = "portal.copy";
  cd.layout = make_pipeline_layout(device, "portal.copy", {w.copy_layout});
  cd.compute.module = gpu::create_shader(device, wgsl::portal_copy, "portal_copy");
  cd.compute.entryPoint = "cs_copy";
  w.p_copy = pipelines.add_compute(device, cd);
}

void bind_portal_targets(gpu::Device& device, PortalWater& w, const FrameTargets& t) {
  // A level with no portal keeps no copy.
  const bool any = !w.pools.empty();
  w.width = any ? t.width : 1;
  w.height = any ? t.height : 1;
  w.behind = make_texture(device, "portal.behind", w.width, w.height, 1, kHdrFormat,
                          wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding);
  w.behind_view = w.behind.CreateView();
  w.copy_group = make_group(device, "portal.copy", w.copy_layout,
                            {w.corner, t.hdr_view, t.depth_view, w.behind_view});
  bind_water(device, w);
}

void set_portals(PortalWater& w, const glass::Plan& plan) {
  w.plan = plan;
  w.pools.clear();
  w.faces.clear();
  w.drop_count = 0;
  w.started = false;
  for (uint32_t i = 0; i < plan.sheets.size(); ++i) {
    const glass::Sheet& s = plan.sheets[i];
    if (s.kind != glass::Kind::portal) continue;
    const auto front =
        std::find_if(w.pools.begin(), w.pools.end(), [&](const PortalWater::Pool& p) {
          const glass::Sheet& f = plan.sheets[p.front];
          return p.back < 0 && f.window == s.window && dot(f.normal, s.normal) < -0.999 &&
                 std::fabs(dot(f.normal, {f.middle.x - s.middle.x, f.middle.y - s.middle.y,
                                          f.middle.z - s.middle.z}) -
                           f.thick) < 0.01;
        });
    if (front != w.pools.end()) {
      front->back = static_cast<int>(i);
      continue;
    }
    PortalWater::Pool p;
    p.front = i;
    const bool round = s.round[0] > 0;
    p.water = water::make_standing(round ? kPi * s.half[0] : s.half[0], s.half[1], w.settings.water,
                                   7919 * (i + 1));
    p.water.round = round;
    p.water.down[0] = -s.across.y;
    p.water.down[1] = -s.up.y;
    w.pools.push_back(std::move(p));
  }
}

namespace {

// A shot of `weight` breaks the surface at `at`, flying the unit way `way` in the sheet's frame: a
// crown and drops on along it, a smaller one back at who fired it, and the whole sheet gives.
void shot_breaks(water::StandingWater& water, const double at[2], const double way[3],
                 double weight, bool on, bool back) {
  const double go = way[2] > 0 ? 1 : -1;
  water::StandingSplash out;
  out.at[0] = at[0];
  out.at[1] = at[1];
  out.wide = 0.050 * std::cbrt(weight);
  out.size = 0.0085 * std::pow(weight, 0.12);
  for (int i = 0; i < 3; ++i) out.way[i] = way[i];
  out.speed = 5.2 * std::pow(weight, 0.2);
  out.drops = static_cast<int>(std::lround(40 * std::sqrt(weight)));
  out.push = go * 3.6 * std::cbrt(weight);
  // It bellies out after the shot and swings back.
  water::stir_standing(water, at[0], at[1], go * 0.9 * std::sqrt(weight), 0.30);
  if (on) {
    water::splash_standing(water, out);
    out.push = 0;
  }
  if (!back) return;
  for (double& c : out.way) c = -c;
  out.speed *= 0.75;
  out.drops = static_cast<int>(std::lround(28 * std::sqrt(weight)));
  water::splash_standing(water, out);
}

// Where the way from `from` to `to` goes in and out of a column, as shares of it; a share outside
// 0..1 or a place past the column's ends is no hit. How many hits.
int column_met(const glass::Sheet& s, const double from[3], const double to[3], double hit[2]) {
  const double x = from[0] - s.axis.x, z = from[2] - s.axis.z;
  const double dx = to[0] - from[0], dz = to[2] - from[2];
  const double a = dx * dx + dz * dz, b = x * dx + z * dz;
  const double under = b * b - a * (x * x + z * z - s.half[0] * s.half[0]);
  if (a < 1e-12 || under <= 0) return 0;
  int n = 0;
  for (const double side : {-1.0, 1.0}) {
    const double k = (-b + side * std::sqrt(under)) / a;
    if (k < 0 || k > 1) continue;
    if (std::fabs(from[1] + (to[1] - from[1]) * k - s.axis.y) > s.half[1]) continue;
    hit[n++] = k;
  }
  return n;
}

}  // namespace

int shoot_portals(PortalWater& w, const double from[3], const double to[3], double weight) {
  const double way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double far = core::hypot3(way[0], way[1], way[2]);
  if (!(far > 0)) return 0;
  int met = 0;
  for (PortalWater::Pool& p : w.pools) {
    const glass::Sheet& s = w.plan.sheets[p.front];
    const bool round = s.round[0] > 0;
    double hits[2];
    int n = 0;
    if (round) {
      n = column_met(s, from, to, hits);
    } else {
      double a[3], b[3];
      in_frame(s, from, a);
      in_frame(s, to, b);
      const double mid = p.back >= 0 ? -s.thick / 2 : 0;
      const double before = a[2] - mid, after = b[2] - mid;
      if ((before > 0) == (after > 0) || before == after) continue;
      hits[n++] = before / (before - after);
    }
    bool here = false;
    for (int h = 0; h < n; ++h) {
      double at[3], q[3], v[3];
      for (int i = 0; i < 3; ++i) at[i] = from[i] + way[i] * hits[h];
      in_frame(s, at, q);
      if (!round && (std::fabs(q[0]) > s.half[0] || std::fabs(q[1]) > s.half[1])) continue;
      way_in_frame(s, q, way, v);
      for (double& c : v) c /= far;
      // A column is met twice: it splashes back where the shot goes in and on where it comes out.
      shot_breaks(p.water, q, v, weight, !round || v[2] > 0, !round || v[2] < 0);
      here = true;
    }
    met += here ? 1 : 0;
  }
  return met;
}

bool cross_portal(PortalWater& w, const double at[3], const double way[3], bool leaving,
                  double half_wide) {
  PortalWater::Pool* best = nullptr;
  double nearest = 2;
  for (PortalWater::Pool& p : w.pools) {
    const glass::Sheet& s = w.plan.sheets[p.front];
    double q[3];
    in_frame(s, at, q);
    const double d =
        std::sqrt(std::pow(std::max(std::fabs(q[0]) - p.water.half[0], 0.0), 2) +
                  std::pow(std::max(std::fabs(q[1]) - s.half[1], 0.0), 2) + q[2] * q[2]);
    if (d >= nearest) continue;
    nearest = d;
    best = &p;
  }
  if (!best) return false;
  const glass::Sheet& s = w.plan.sheets[best->front];
  const bool round = s.round[0] > 0;
  double q[3], v[3];
  in_frame(s, at, q);
  way_in_frame(s, q, way, v);
  // The splash meets who goes in, so it flies against their way; who comes out carries it along.
  double side = v[2] > 0 ? 1 : -1;
  if (!leaving) side = -side;
  if (std::fabs(v[2]) < 0.2) side = q[2] < 0 ? -1 : 1;
  if (best->back < 0) side = 1;  // a column too: outward
  const double fast = std::clamp(std::fabs(v[2]), 2.0, 9.0);
  water::StandingSplash out;
  out.at[0] = round ? q[0] : std::clamp(q[0], -s.half[0] * 0.7, s.half[0] * 0.7);
  out.at[1] = std::clamp(q[1], -s.half[1] * 0.7, s.half[1] * 0.7);
  out.wide = half_wide * 0.8;
  out.way[0] = 0.12 * v[0] / fast;
  out.way[1] = 0.10;
  out.way[2] = side;
  out.speed = 1.6 + 0.38 * fast;
  out.size = 0.010;
  out.drops = 230;
  out.push = (leaving ? 1 : -1) * side * (0.9 + 0.16 * fast);
  water::splash_standing(best->water, out);
  // The body breaks the surface over all its height, not at one point.
  out.drops = 60;
  out.wide = half_wide * 0.55;
  // A body stands up along the sheet, and not at all along one that lies flat.
  const double middle = out.at[1], tall = std::fabs(s.up.y);
  for (const double up : {-0.5, 0.45}) {
    out.at[1] = std::clamp(middle + up * tall, -s.half[1] * 0.85, s.half[1] * 0.85);
    water::splash_standing(best->water, out);
  }
  return true;
}

namespace {

// What the waters in view cover of the picture, in clip units.
struct Extent {
  double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9};
};

// The waters the glass has in view, the nearest first; the pools that move are told so.
std::vector<uint32_t> pools_in_view(PortalWater& w, const Glass& glass, const FrameView& view,
                                    std::span<const uint8_t> hidden, size_t& moving) {
  std::vector<uint8_t> drawn(w.plan.sheets.size(), 0);
  for (const uint32_t i : glass.order)
    if (i < drawn.size()) drawn[i] = 1;
  std::vector<std::pair<double, uint32_t>> near;
  for (uint32_t i = 0; i < w.pools.size(); ++i) {
    PortalWater::Pool& p = w.pools[i];
    p.in_view = false;
    const bool gone = p.front < hidden.size() && hidden[p.front] != 0;
    if (gone || (!drawn[p.front] && (p.back < 0 || !drawn[static_cast<size_t>(p.back)]))) continue;
    const Vec3& m = glass.plan.sheets[p.front].middle;  // a column's as it is turned now
    near.emplace_back(core::hypot3(m.x - view.eye[0], m.y - view.eye[1], m.z - view.eye[2]), i);
  }
  std::sort(near.begin(), near.end());
  std::vector<uint32_t> seen;
  moving = 0;
  for (const auto& [d, i] : near) {
    w.pools[i].in_view = seen.size() < kMaxPortalWaters && d < w.settings.see_m;
    moving += w.pools[i].in_view ? 1 : 0;
    seen.push_back(i);
  }
  return seen;
}

// A splash behind one's back goes on, or it would wait there to be seen.
void step_unseen(PortalWater& w, double dt) {
  for (PortalWater::Pool& p : w.pools)
    if (!p.in_view && (!p.water.drops.empty() || !p.water.crowns.empty()))
      water::step_standing(p.water, dt, {});
}

// Who stands before a water, in its own frame and measured from the face they are before, the
// nearest first.
void bodies_before(const PortalWater& w, const PortalWater::Pool& p,
                   std::span<const PortalBody> bodies, std::vector<water::StandingBody>& about) {
  const glass::Sheet& f = w.plan.sheets[p.front];
  about.clear();
  for (const PortalBody& b : bodies) {
    water::StandingBody o;
    o.id = b.id;
    in_frame(f, b.at, o.at);
    if (p.back >= 0)
      o.at[2] += o.at[2] < -f.thick / 2 ? f.thick : 0;
    else if (o.at[2] < 0)
      continue;
    // Whoever stands on a sheet that lies flat is as far from it as their feet are.
    const double flat = std::fabs(f.normal.y), feet = flat * (b.half_high - b.half_wide);
    o.half[0] = b.half_wide;
    o.half[1] = b.half_high - feet;
    o.at[2] -= std::clamp(o.at[2], -feet, feet);
    about.push_back(o);
  }
  const auto off = [](const water::StandingBody& o) {
    return std::fabs(o.at[2]) + std::fabs(o.at[0]);
  };
  std::stable_sort(about.begin(), about.end(),
                   [&](const auto& a, const auto& b) { return off(a) < off(b); });
  if (about.size() > water::kMaxStandingBodies) about.resize(water::kMaxStandingBodies);
}

// The faces of one water that the glass draws, in the glass's order, and its drops once.
void add_faces(PortalWater& w, const Glass& glass, const FrameUniforms& frame, uint32_t pool,
               uint32_t layer, std::vector<Row>& rows, Extent& box) {
  const PortalWater::Pool& p = w.pools[pool];
  const glass::Sheet& f = w.plan.sheets[p.front];
  // Still water is one flat cell over a whole layer.
  const bool still = layer == kStill;
  double hold[2] = {0, 0};
  if (!still) water::standing_holds(p.water, hold);
  bool drops_taken = still;
  for (const uint32_t i : glass.order) {
    const bool front = i == p.front;
    if (!front && static_cast<int>(i) != p.back) continue;
    const auto r = static_cast<uint32_t>(w.faces.size());
    const uint32_t nx = still ? (f.round[0] > 0 ? 32 : 1) : static_cast<uint32_t>(p.water.nx);
    const uint32_t ny = still ? 1 : static_cast<uint32_t>(p.water.ny);
    const uint32_t wide = still ? kCells : nx, high = still ? kCells : ny;
    rows.push_back(
        {{static_cast<float>(hold[0]), static_cast<float>(hold[1]), front ? 1.0f : -1.0f, 0},
         {static_cast<float>(p.water.half[0]), static_cast<float>(p.water.half[1]),
          static_cast<float>(wide) / static_cast<float>(kCells),
          static_cast<float>(high) / static_cast<float>(kCells)},
         {nx, ny, layer, i},
         {static_cast<float>(f.across.x), static_cast<float>(f.across.y),
          static_cast<float>(f.across.z), static_cast<float>(f.round[0])},
         {static_cast<float>(f.axis.x), static_cast<float>(f.axis.y), static_cast<float>(f.axis.z),
          static_cast<float>(f.round[1])}});
    w.faces.push_back({pool, layer, i, front ? 1.0f : -1.0f, nx * ny * 6});
    const double out = still ? 0.05 : p.water.drops.empty() ? 0.2 + w.settings.water.reach : 1.6;
    take_rect(frame, w.plan.sheets[i], out, box.lo, box.hi);
    if (!drops_taken) take_drops(w, p.water, r);
    drops_taken = true;
  }
}

// The picture's rectangle the copy and the view through need: a little past the water, since the
// view through bends. The clip's up is the picture's down.
void to_pixels(PortalWater& w, const Extent& box) {
  const uint32_t size[2] = {w.width, w.height};
  const double from[2] = {box.lo[0], -box.hi[1]}, to[2] = {box.hi[0], -box.lo[1]};
  for (int k = 0; k < 2; ++k) {
    const double a = std::clamp(from[k] * 0.5 + 0.44, 0.0, 1.0);
    const double b = std::clamp(to[k] * 0.5 + 0.56, 0.0, 1.0);
    w.rect[k] = static_cast<uint32_t>(a * size[k]);
    w.rect[k + 2] = static_cast<uint32_t>(std::ceil(b * size[k])) - w.rect[k];
  }
}

LookRow look_row(const PortalLook& l, double time_s) {
  return {{l.keep[0], l.keep[1], l.keep[2], l.milk},
          {l.thread[0], l.thread[1], l.thread[2], l.deep},
          {l.mote[0], l.mote[1], l.mote[2], l.bend},
          {l.mirror_who, 0, 0, 0},
          {l.mirror, l.ripple, l.spread, static_cast<float>(std::fmod(time_s, 4096.0))}};
}

}  // namespace

void prepare_portal_water(gpu::Device& device, PortalWater& w, const Glass& glass,
                          const FrameView& view, const FrameUniforms& frame,
                          std::span<const PortalBody> bodies, std::span<const uint8_t> hidden) {
  w.faces.clear();
  w.drop_rows.clear();
  w.drop_count = 0;
  const double dt = w.started ? std::clamp(view.time_s - w.clock, 0.0, 0.1) : 0;
  w.clock = view.time_s;
  w.started = true;
  if (w.pools.empty() || w.width != static_cast<uint32_t>(frame.size[0])) return;

  size_t moving = 0;
  const std::vector<uint32_t> seen = pools_in_view(w, glass, view, hidden, moving);
  step_unseen(w, dt);
  Extent box;
  std::vector<Row> rows;
  std::vector<water::StandingBody> about;
  for (size_t k = seen.size(); k-- > 0;) {  // the farthest first
    const uint32_t layer = k < moving ? static_cast<uint32_t>(k) : kStill;
    if (layer != kStill) {
      PortalWater::Pool& p = w.pools[seen[k]];
      bodies_before(w, p, bodies, about);
      water::step_standing(p.water, dt, about);
      upload_field(device, w, p.water, layer);
    }
    add_faces(w, glass, frame, seen[k], layer, rows, box);
  }
  if (w.faces.empty()) return;
  to_pixels(w, box);
  if (rows.size() > w.rows_held) {
    w.rows_held = static_cast<uint32_t>(2 * w.pools.size());
    w.rows =
        make_buffer(device, "portal.rows", w.rows_held * sizeof(Row), BU::Storage | BU::CopyDst);
    bind_water(device, w);
  }
  device.queue.WriteBuffer(w.corner, 0, w.rect, sizeof w.rect);
  device.queue.WriteBuffer(w.rows, 0, rows.data(), rows.size() * sizeof(Row));
  if (w.drop_count > 0)
    device.queue.WriteBuffer(w.drops, 0, w.drop_rows.data(), w.drop_rows.size() * sizeof(float));
  const LookRow look = look_row(w.settings.look, view.time_s);
  device.queue.WriteBuffer(w.look, 0, &look, sizeof look);
}

void encode_portal_water(const PortalWater& w, const Glass& glass,
                         const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                         const FrameGroup& frame) {
  if (w.faces.empty() || w.rect[2] == 0 || w.rect[3] == 0) return;
  {
    wgpu::ComputePassEncoder pass = rec.compute(encoder, "portal.copy");
    pass.SetPipeline(pipelines.compute(w.p_copy));
    pass.SetBindGroup(0, w.copy_group);
    pass.DispatchWorkgroups((w.rect[2] + 7) / 8, (w.rect[3] + 7) / 8);
    ++rec.current().dispatches;
    pass.End();
  }
  wgpu::RenderPassEncoder pass = open_over_pass(rec, encoder, targets, "portal.water");
  pass.SetBindGroup(0, frame.surface);
  pass.SetBindGroup(1, glass.pane_group);
  pass.SetBindGroup(2, w.group);
  pass.SetPipeline(pipelines.render(w.p_sheet));
  for (uint32_t i = 0; i < w.faces.size(); ++i) {
    pass.Draw(w.faces[i].vertices, 1, 0, i);
    ++rec.current().draws;
  }
  if (w.drop_count > 0) {
    pass.SetPipeline(pipelines.render(w.p_drop));
    pass.Draw(6, w.drop_count);
    ++rec.current().draws;
  }
  pass.End();
}

}  // namespace ge::render
