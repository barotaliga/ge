// The living light's GPU side: the uploads, the frame's guests and figure pairs, the two passes.
//
// ge:summary Defines the living light's GPU side: uploads, guests' jobs, figure pairs, the passes
// ge:keywords relight create_relight set_relight_field prepare_relight encode_relight relight_sheet
// ge:skill render
// ge:test tests/render_relight_test.cpp
#include "render/relight.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
#include "relight/lattice.hpp"
#include "relight/store.hpp"
#include "render/relight_bounce.wgsl.hpp"
#include "render/relight_doors.hpp"
#include "render/relight_guests.hpp"
#include "render/relight_guests.wgsl.hpp"
#include "render/relight_ways.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
constexpr uint32_t kTileWords = 16;  // relight_types.wgsl's kRelightTileWords
constexpr uint32_t kPageSide = relight::kPoints, kRestSide = relight::kRestPoints;
// Pages a row of an atlas: powers of two, so the shader finds a page by a shift and not a division
// (relight_types.wgsl's kRelightPageShift, kRelightRestShift).
constexpr uint32_t kPageRow = 1u << 8, kRestRow = 1u << 9;
constexpr uint32_t kPagesWidth = kPageRow * kPageSide, kRestWidth = kRestRow * kRestSide;
constexpr int kBounceTail = 24;  // half rounds the light goes on round after the last change
constexpr float kBounceEvery = 0.0065f;  // s between half rounds: every frame up to 150 a second
constexpr float kSkyShows = 0.01f;    // of its brightest piece: a change of the sky worth a bounce
constexpr float kShadeComes = 0.15f;  // s a figure's shadow from one more lamp takes to come
constexpr uint32_t kDispatchRow = 256, kBounceRow = 16384;

// The figures' ways, then the doors', which a lamp tells by how many lamps' worth of them lie
// before.
constexpr uint32_t kFigureWays = kRelightPairs * kRelightWays;
constexpr uint32_t kFirstDoorWays = kFigureWays / kRelightDoorWords;
static_assert(kFigureWays % kRelightDoorWords == 0 && kRelightDoorWords == 512,
              "match relight.wgsl");

struct GpuLamp {
  float pos[3], near2;
  float colour[3], inv_reach;
  float dir[3];
  uint32_t kind;
  float radius, cone0, cone1;
  uint32_t shades;
};
static_assert(sizeof(GpuLamp) == 64, "match relight_types.wgsl's RelightLamp");

struct GpuShade {
  float axis[4], range[4], place[4], across[4];
};

struct GpuBody {
  uint32_t lamps[4], seen[4];
  float place[4], cube[6][4];
};

struct GpuInfo {
  uint32_t counts[4], rows[4], info[4];
  float sizes_a[4], sizes_b[4], sizes_c[4];
  GpuLamp guests[16];
  GpuShade shades[kRelightPairs];
  GpuBody bodies[kRelightBodies];
  float doors[kRelightDoors][2][4];
};
static_assert(sizeof(GpuInfo) ==
                  96 + 64 * 16 + 64 * kRelightPairs + 144 * kRelightBodies + 32 * kRelightDoors,
              "match RelightInfo");

GpuLamp pack_lamp(const bake::Light& l, float level) {
  GpuLamp g{};
  const double near = std::max(l.radius, l.core);
  for (int k = 0; k < 3; k++) {
    g.pos[k] = static_cast<float>(l.pos[k]);
    g.dir[k] = static_cast<float>(l.dir[k]);
    g.colour[k] = static_cast<float>(l.colour[k]) * level;
  }
  g.near2 = static_cast<float>(near * near);
  g.inv_reach = l.reach > 0 ? static_cast<float>(1 / l.reach) : 0.0f;
  g.kind = static_cast<uint32_t>(l.kind);
  g.radius = static_cast<float>(l.radius);
  g.cone0 = static_cast<float>(l.cone_cos[0]);
  g.cone1 = static_cast<float>(l.cone_cos[1]);
  return g;
}

uint32_t halves(float a, float b) {
  return static_cast<uint32_t>(float_to_half(a)) | static_cast<uint32_t>(float_to_half(b)) << 16;
}

// 0..1 as a byte.
uint32_t byte_of(float share) {
  return static_cast<uint32_t>(std::lround(std::clamp(share, 0.0f, 1.0f) * 255));
}

double brightest(const bake::Light& l) { return std::max({l.colour[0], l.colour[1], l.colour[2]}); }

wgpu::Buffer upload(gpu::Device& device, const char* label, const void* data, size_t bytes) {
  wgpu::Buffer b = make_buffer(device, label, std::max<size_t>(bytes, 16), BU::Storage);
  if (bytes > 0) device.queue.WriteBuffer(b, 0, data, bytes);
  return b;
}

// Square pages of `side` texels laid `row` to a row, four bytes a texel.
wgpu::Texture page_atlas(gpu::Device& device, const char* label, wgpu::TextureFormat format,
                         const uint8_t* texels, uint32_t count, uint32_t side, uint32_t row,
                         uint32_t* height) {
  const uint32_t width = row * side;
  *height = std::max((count + row - 1) / row, 1u) * side;
  wgpu::Texture t = make_texture(device, label, width, *height, 1, format,
                                 wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  std::vector<uint8_t> all(size_t{width} * *height * 4, 0);
  for (uint32_t p = 0; p < count; p++) {
    for (uint32_t y = 0; y < side; y++) {
      const size_t to = (size_t{p / row * side + y} * width + size_t{p % row} * side) * 4;
      std::memcpy(&all[to], &texels[(size_t{p} * side + y) * side * 4], size_t{side} * 4);
    }
  }
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = t;
  wgpu::TexelCopyBufferLayout lay{};
  lay.bytesPerRow = width * 4;
  lay.rowsPerImage = *height;
  const wgpu::Extent3D size{width, *height, 1};
  device.queue.WriteTexture(&dst, all.data(), all.size(), &lay, &size);
  return t;
}

// What of relight.wgsl's group a figure reads: all but the four textures of the walls' tiles.
constexpr uint32_t kFigureReads = ~frame_bits({4, 5, 6, 7});

// The frame's info as `still_group` reads it: no guest lights a tile or a figure, no live bounce.
void write_still_info(gpu::Device& device, Relight& r) {
  r.staged_still = r.staged_info;
  GpuInfo& u = *reinterpret_cast<GpuInfo*>(r.staged_still.data());
  for (GpuLamp& g : u.guests) std::fill(std::begin(g.colour), std::end(g.colour), 0.0f);
  u.rows[2] = u.rows[3] = 0;
  device.queue.WriteBuffer(r.still_info, 0, r.staged_still.data(), r.staged_still.size());
}

GpuInfo& info_of(Relight& r) { return *reinterpret_cast<GpuInfo*>(r.staged_info.data()); }
GpuLamp* lamps_of(Relight& r) { return reinterpret_cast<GpuLamp*>(r.staged_lamps.data()); }

}  // namespace

void create_relight(gpu::Device& device, gpu::PipelineSet& pipelines, Relight& r,
                    const wgpu::BindGroupLayout& trace, const RelightSettings& settings) {
  r.settings = settings;
  r.settings.max_guest_tiles = std::min(settings.max_guest_tiles, 65535u);
  const auto layout = [&](uint32_t reads) {
    return make_layout(device, "relight",
                       {Slot::uniform, Slot::storage_shade, Slot::storage_shade,
                        Slot::storage_shade, Slot::texture, Slot::texture, Slot::texture,
                        Slot::texture, Slot::depth, Slot::sampler, Slot::compare},
                       wgpu::ShaderStage::Fragment, reads);
  };
  r.layout = layout(~0u);
  r.figure_layout = layout(kFigureReads);
  r.guests_layout =
      make_layout(device, "relight.guests",
                  {Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::storage_read,
                   Slot::storage_read, Slot::storage, Slot::storage, Slot::store_rgba8},
                  wgpu::ShaderStage::Compute);
  r.bounce_layout = make_layout(
      device, "relight.bounce",
      {Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::storage_read,
       Slot::storage_read, Slot::storage_read, Slot::storage, Slot::storage, Slot::storage_read},
      wgpu::ShaderStage::Compute);
  wgpu::ComputePipelineDescriptor c{};
  c.label = "relight.guests";
  c.layout = make_pipeline_layout(device, "relight.guests", {r.guests_layout, trace});
  c.compute.module = gpu::create_shader(device, wgsl::relight_guests, "relight_guests");
  c.compute.entryPoint = "guests_main";
  r.p_guests = pipelines.add_compute(device, c);
  c.layout = make_pipeline_layout(device, "relight.bounce", {r.bounce_layout});
  c.compute.module = gpu::create_shader(device, wgsl::relight_bounce, "relight_bounce");
  c.label = "relight.send";
  c.compute.entryPoint = "send_main";
  r.p_send = pipelines.add_compute(device, c);
  c.label = "relight.gather";
  c.compute.entryPoint = "gather_main";
  r.p_gather = pipelines.add_compute(device, c);
  c.label = "relight.through";
  c.compute.entryPoint = "through_main";
  r.p_through = pipelines.add_compute(device, c);
  c.label = "relight.door_lamps";
  c.compute.entryPoint = "door_lamps_main";
  r.p_door_lamps = pipelines.add_compute(device, c);
  r.shade_atlas =
      make_texture(device, "relight.shades", kRelightShadeSide, kRelightShadeSide, 1,
                   wgpu::TextureFormat::Depth32Float,
                   wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  r.shade_view = r.shade_atlas.CreateView();
}

void set_relight_field(gpu::Device& device, Relight& r, const relight::Field& field,
                       std::span<const bake::Light> lamps) {
  r.tiles = static_cast<uint32_t>(field.tiles.size());
  r.nodes = static_cast<uint32_t>(field.nodes.size());
  r.still.clear();
  for (size_t i = 0; i < lamps.size(); i++) r.still.push_back(relight::field_lamp(field, lamps, i));
  r.level.assign(lamps.size(), 1.0f);
  r.sway.clear();
  r.glows = field.glows;
  r.glow_level.assign(field.glows.size(), 1.0f);
  r.sky_built = r.sky_sent = field.dome;
  r.bounce_left = 0;
  r.changed = true;
  set_relight_gates(device, r, field);
  // The book: the sheets' tables, then the tiles.
  std::vector<uint32_t> book(relight::lent_table(field));
  const auto first_tile = static_cast<uint32_t>(book.size());
  book.resize(book.size() + size_t{r.tiles} * kTileWords);
  std::vector<uint32_t> grounds(size_t{r.tiles} * 8);
  r.rounds.resize(r.tiles);
  for (uint32_t t = 0; t < r.tiles; t++) {
    const relight::Tile& tile = field.tiles[t];
    uint32_t* w = &book[first_tile + size_t{t} * kTileWords];
    for (uint32_t k = 0; k < relight::kSlots; k += 2)
      w[k / 2] = uint32_t{tile.lamps[k]} | uint32_t{tile.lamps[k + 1]} << 16;
    w[4] = uint32_t{tile.partial} | uint32_t{tile.named} << 8;
    w[5] = tile.page[0];
    w[6] = tile.page[1];
    w[7] = halves(tile.gain[0], tile.gain[1]);
    w[8] = halves(tile.gain[2], tile.gain[3]);
    for (uint32_t k = 0; k < 4; k++) w[9 + k] = tile.node[k];
    for (uint32_t k = 0; k < 3; k++) w[13 + k] = tile.used[k];
    uint32_t* g = &grounds[size_t{t} * 8];
    g[0] = tile.sheet;
    g[1] = static_cast<uint32_t>(tile.x);
    g[2] = static_cast<uint32_t>(tile.y);
    g[3] = 0;
    for (int k = 0; k < 3; k++) g[3] |= byte_of(tile.albedo[k]) << (8 * k);
    for (uint32_t k = 0; k < relight::kSlots; k += 2)
      g[4 + k / 2] = halves(tile.share[k], tile.share[k + 1]);
    Relight::Round& o = r.rounds[t];
    const relight::Sheet& sh = field.sheets[tile.sheet];
    for (int k = 0; k < 3; k++) {
      o.c[k] = tile.centre[k];
      o.n[k] = static_cast<float>(sh.n[k]);
    }
    o.r = tile.radius;
    o.d = static_cast<float>(sh.d);
  }
  std::vector<float> sheets;
  sheets.reserve(field.sheets.size() * 12);
  for (const relight::Sheet& s : field.sheets) {
    for (const double* a : {s.u, s.v, s.n}) {
      for (int k = 0; k < 3; k++) sheets.push_back(static_cast<float>(a[k]));
      sheets.push_back(a == s.n ? static_cast<float>(s.d) : 0.0f);
    }
  }
  // The links behind their nodes' firsts.
  std::vector<uint32_t> links(field.links.size() + r.nodes + 1);
  for (uint32_t n = 0; n < r.nodes; n++) links[n] = field.nodes[n].first + r.nodes + 1;
  links[r.nodes] = static_cast<uint32_t>(links.size());
  for (size_t l = 0; l < field.links.size(); l++)
    links[r.nodes + 1 + l] =
        field.links[l].tile << 10 | relight::pack_link_weight(field.links[l].weight);
  r.book = upload(device, "relight.book", book.data(), book.size() * 4);
  r.grounds = upload(device, "relight.grounds", grounds.data(), grounds.size() * 4);
  r.sheets = upload(device, "relight.sheets", sheets.data(), sheets.size() * 4);
  r.links = upload(device, "relight.links", links.data(), links.size() * 4);
  // Made zeroed: no guest, no change of the bounce.
  const uint32_t kept_words = r.settings.max_guest_tiles * kPageSide * kPageSide;
  r.live = make_buffer(device, "relight.live",
                       (uint64_t{r.tiles} + r.nodes) * 8 + uint64_t{kept_words} * 4 +
                           uint64_t{kFigureWays} * 4 +
                           (lamps.size() + kRelightGuests) * kRelightDoorWords * 4,
                       BU::Storage | BU::CopySrc);
  r.means = make_buffer(device, "relight.means", uint64_t{r.tiles} * 16 + 16, BU::Storage);
  r.sent = make_buffer(device, "relight.sent", (field.senders() + uint64_t{r.through}) * 8 + 16,
                       BU::Storage);
  r.jobs =
      make_buffer(device, "relight.jobs", uint64_t{r.settings.max_guest_tiles} * 32, BU::Storage);
  r.changes = make_buffer(device, "relight.changes",
                          (lamps.size() + relight_gate_rows(r)) * 16 + 16, BU::Storage);
  r.lamps = make_buffer(device, "relight.lamps", (lamps.size() + 1) * sizeof(GpuLamp), BU::Storage);
  r.info = make_buffer(device, "relight.info", sizeof(GpuInfo), BU::Uniform);
  r.still_info = make_buffer(device, "relight.still_info", sizeof(GpuInfo), BU::Uniform);

  std::vector<uint32_t> rest(field.rest.size() / 3);
  for (size_t i = 0; i < rest.size(); i++) rest[i] = relight::pack_light(&field.rest[i * 3]);
  uint32_t pages_h = 0, rest_h = 0, guest_h = 0;
  r.pages = page_atlas(device, "relight.pages", wgpu::TextureFormat::RGBA8Unorm, field.pages.data(),
                       static_cast<uint32_t>(field.page_count()), kPageSide, kPageRow, &pages_h);
  r.rest = page_atlas(device, "relight.rest", wgpu::TextureFormat::RGB9E5Ufloat,
                      reinterpret_cast<const uint8_t*>(rest.data()), r.tiles, kRestSide, kRestRow,
                      &rest_h);
  r.lean = page_atlas(device, "relight.lean", wgpu::TextureFormat::RGBA8Snorm,
                      reinterpret_cast<const uint8_t*>(field.lean.data()), r.tiles, kRestSide,
                      kRestRow, &rest_h);
  guest_h = (r.settings.max_guest_tiles + kPageRow - 1) / kPageRow * kPageSide;
  r.guest_pages = make_texture(
      device, "relight.guest_pages", kPagesWidth, guest_h, 1, wgpu::TextureFormat::RGBA8Unorm,
      wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::StorageBinding);

  reset_relight_guests(r);
  reset_door_ways(r.door_ways, lamps.size() + kRelightGuests, &field);
  r.holds.clear();
  r.staged_info.assign(sizeof(GpuInfo), 0);
  r.staged_lamps.assign((lamps.size() + 1) * sizeof(GpuLamp), 0);
  GpuInfo& u = info_of(r);
  u.counts[0] = r.tiles;
  u.counts[1] = r.nodes;
  u.counts[2] = first_tile;
  u.counts[3] = (r.tiles + r.nodes) * 2;
  u.rows[0] = field.sent_held ? 1 : 0;
  u.info[0] = r.tiles * 2;
  u.info[2] = static_cast<uint32_t>(lamps.size());
  u.info[3] = u.counts[3] + kept_words;
  u.sizes_a[0] = 1.0f / kPagesWidth;
  u.sizes_a[1] = 1.0f / static_cast<float>(pages_h);
  u.sizes_a[2] = 1.0f / kRestWidth;
  u.sizes_a[3] = 1.0f / static_cast<float>(rest_h);
  u.sizes_b[0] = 1.0f / kPagesWidth;
  u.sizes_b[1] = kRelightShadeSide;
  u.sizes_b[2] = u.sizes_b[3] = 1.0f / kRelightShadeSide;
  u.sizes_c[0] = static_cast<float>(kPagesWidth) / static_cast<float>(guest_h);
  u.sizes_c[1] = static_cast<float>(field.spacing);

  wgpu::SamplerDescriptor sd{};
  sd.label = "relight.linear";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  const wgpu::Sampler linear = device.device.CreateSampler(&sd);
  sd.label = "relight.compare";
  sd.compare = wgpu::CompareFunction::LessEqual;
  const wgpu::Sampler compare = device.device.CreateSampler(&sd);
  const auto group = [&](const wgpu::BindGroupLayout& layout, uint32_t reads,
                         const wgpu::Buffer& info) {
    return make_group(
        device, "relight", layout,
        {info, r.book, r.lamps, r.live, r.pages.CreateView(), r.rest.CreateView(),
         r.lean.CreateView(), r.guest_pages.CreateView(), r.shade_view, linear, compare},
        reads);
  };
  r.group = group(r.layout, ~0u, r.info);
  r.figure_group = group(r.figure_layout, kFigureReads, r.info);
  r.still_group = group(r.layout, ~0u, r.still_info);
  r.still_figure_group = group(r.figure_layout, kFigureReads, r.still_info);
  r.guests_group = make_group(
      device, "relight.guests", r.guests_layout,
      {r.info, r.jobs, r.grounds, r.sheets, r.book, r.live, r.means, r.guest_pages.CreateView()});
  r.bounce_group =
      make_group(device, "relight.bounce", r.bounce_layout,
                 {r.info, r.grounds, r.book, r.changes, r.means, r.links, r.live, r.sent, r.gates});
}

RelightSheet relight_sheet(const relight::Field& field, uint32_t triangle) {
  RelightSheet out{};
  const uint32_t s = field.tri_sheet[triangle];
  out.box[3] = -1;
  if (s == relight::kNone) return out;
  const relight::Sheet& sh = field.sheets[s];
  for (int k = 0; k < 3; k++) {
    out.u[k] = static_cast<float>(sh.u[k] / field.spacing);
    out.v[k] = static_cast<float>(sh.v[k] / field.spacing);
  }
  out.box[0] = sh.tx;
  out.box[1] = sh.ty;
  out.box[2] = static_cast<int32_t>(sh.w | sh.h << 16);
  out.box[3] = static_cast<int32_t>(sh.first);
  return out;
}

namespace {

void set_levels(Relight& r, std::vector<float>& level, std::span<const float> levels) {
  for (size_t i = 0; i < level.size(); i++) {
    const float to = i < levels.size() ? levels[i] : 1.0f;
    if (std::fabs(to - level[i]) > 1e-4f) r.changed = true;
    level[i] = to;
  }
}

}  // namespace

void set_relight_levels(Relight& r, std::span<const float> levels) {
  set_levels(r, r.level, levels);
}

void set_relight_sway(Relight& r, std::span<const std::array<float, 3>> off) {
  r.sway.assign(off.begin(), off.end());
}

void set_relight_glows(Relight& r, std::span<const float> levels) {
  set_levels(r, r.glow_level, levels);
}

void set_relight_sky(Relight& r, const bake::SkyDome& sky) {
  if (!r.sky_sent) return;
  float most = 0, moved = 0;
  for (size_t p = 0; p < sky.light.size(); p++) {
    for (size_t k = 0; k < 3; k++) {
      most = std::max({most, sky.light[p][k], r.sky_sent->light[p][k]});
      moved = std::max(moved, std::fabs(sky.light[p][k] - r.sky_sent->light[p][k]));
    }
  }
  if (moved <= most * kSkyShows) return;
  r.sky_sent = sky;
  r.changed = true;
}

namespace {

// The two ways across a cone's axis `a`, `v` the axis x `u`: from a turned copy of the axis
// (y up, or the axis itself turned).
void ways_across(const double a[3], double u[3], double v[3]) {
  const bool steep = std::fabs(a[1]) >= 0.95;
  const double side[3] = {steep ? a[1] : 0, steep ? a[2] : 1, steep ? a[0] : 0};
  double sum = 0;
  for (int k = 0, i = 1, j = 2; k < 3; i = j, j = k++) {
    u[k] = side[i] * a[j] - side[j] * a[i];
    sum += u[k] * u[k];
  }
  const double unit = 1 / std::sqrt(sum);
  for (int k = 0; k < 3; k++) u[k] *= unit;
  for (int k = 0, i = 1, j = 2; k < 3; i = j, j = k++) v[k] = a[i] * u[j] - a[j] * u[i];
}

// A tight cone from a lamp round a figure; from inside its round, as wide as a cone is worth.
struct Cone {
  double axis[3], u[3], v[3];
  double tan, near, far;
};

// A cone's tangent, 73 degrees: past it a tile's texels are coarse.
constexpr double kWidest = 3.2;
// Of the way to the middle: what is held right at the lamp is no wall before it.
constexpr double kNearShare = 0.15;

bool cone_round(const float from[3], const RelightFigure& f, Cone& c) {
  const double way[3] = {double{f.centre[0]} - from[0], double{f.centre[1]} - from[1],
                         double{f.centre[2]} - from[2]};
  const double round = double{f.radius} * f.radius,
               apart = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
  const double d = std::sqrt(apart);
  if (d < 0.02) return false;
  std::transform(way, way + 3, c.axis, [d](double x) { return x / d; });
  ways_across(c.axis, c.u, c.v);
  // A texel's room past its outline.
  const double outline = apart > round ? f.radius / std::sqrt(apart - round) * 1.03 : kWidest;
  c.tan = std::min(outline, kWidest);
  c.near = std::max({d - f.radius, d * kNearShare, 0.02});
  c.far = d + f.radius;
  return true;
}

// The cone as the shader reads it and as the figure is drawn through it: a point's place on each
// row's axis from the lamp, the depth 0 at `near` and 1 at `far`, over its distance along the cone.
void look_through(const Cone& c, const float from[3], GpuShade& s, RelightPair& p) {
  const double deep = c.far / (c.far - c.near);
  const struct {
    const double* axis;
    double scale, less;
  } rows[4] = {
      {c.u, 1 / c.tan, 0}, {c.v, 1 / c.tan, 0}, {c.axis, deep, deep * c.near}, {c.axis, 1, 0}};
  for (size_t r = 0; r < 4; r++) {
    double lamp = 0;
    for (size_t k = 0; k < 3; k++) {
      p.view[k * 4 + r] = static_cast<float>(rows[r].axis[k] * rows[r].scale);
      lamp += rows[r].axis[k] * from[k];
    }
    p.view[12 + r] = static_cast<float>(-lamp * rows[r].scale - rows[r].less);
  }
  std::copy_n(from, 3, p.eye);
  for (size_t k = 0; k < 3; k++) {
    s.axis[k] = static_cast<float>(c.axis[k]);
    s.across[k] = static_cast<float>(c.u[k]);
  }
  s.axis[3] = static_cast<float>(c.tan);
  s.range[0] = static_cast<float>(c.near);
  s.range[1] = static_cast<float>(c.far);
}

void stage_bodies(Relight& r, std::span<const RelightFigure> figures,
                  const uint32_t place[kRelightGuests]) {
  GpuInfo& u = info_of(r);
  const size_t still = r.still.size();
  for (size_t f = 0; f < std::min<size_t>(figures.size(), kRelightBodies); f++) {
    GpuBody& b = u.bodies[f];
    const relight::BodyLight none;
    const relight::BodyLight& l = figures[f].light != nullptr ? *figures[f].light : none;
    for (size_t i = 0; i < relight::kBodyLamps; i++) {
      const uint32_t who = l.lamp[i];
      const bool guest = who != relight::kNoLamp && who >= still && who - still < kRelightGuests;
      b.lamps[i] = guest ? static_cast<uint32_t>(still) + place[who - still] : who;
      b.seen[i] = 0;
      for (size_t h = 0; h < 3; h++) b.seen[i] |= byte_of(l.seen[i][h]) << (8 * h);
    }
    b.place[0] = l.middle;
    b.place[1] = 1 / std::max(l.half, 0.01f);
    b.place[2] = l.gain;
    b.place[3] = figures[f].shaded ? 0.0f : 1.0f;
    for (size_t way = 0; way < 6; way++)
      for (size_t k = 0; k < 3; k++) b.cube[way][k] = l.cube[way][k];
  }
}

// The share of a shadow left as the lamp comes into the figure itself, where it has none. Its round
// is mostly air: a gun's flash stands well inside it and before the body. Nor does a small thing
// shade a lamp of its own, a torch its flame.
float clear_of(const double eye[3], const RelightFigure& f) {
  double d2 = 0;
  for (int k = 0; k < 3; k++) d2 += (eye[k] - f.centre[k]) * (eye[k] - f.centre[k]);
  const double d = std::sqrt(d2), off = d / std::max(double{f.radius}, 1e-6);
  return static_cast<float>(std::clamp(std::min((off - 0.35) / 0.15, (d - 0.3) / 0.15), 0.0, 1.0));
}

// How much of a spot's light any of the figure's round stands in, by the cone alone: 0 for a spot
// that looks past him, 1 for every other lamp.
double in_cone(const bake::Light& l, const RelightFigure& f) {
  if (l.kind != bake::LightKind::spot) return 1;
  double d2 = 0, along = 0;
  for (int k = 0; k < 3; k++) {
    const double way = f.centre[k] - l.pos[k];
    d2 += way * way;
    along += way * l.dir[k];
  }
  const double r2 = double{f.radius} * f.radius;
  if (d2 <= r2) return 1;
  // The round's side nearest the axis: the angle to its middle less half the angle it fills.
  const double c = along / std::sqrt(d2), rc = std::sqrt(1 - r2 / d2), rs = std::sqrt(r2 / d2);
  const double side = c >= rc ? 1 : c * rc + std::sqrt(std::max(0.0, 1 - c * c)) * rs;
  const double t =
      std::clamp((side - l.cone_cos[1]) / std::max(l.cone_cos[0] - l.cone_cos[1], 1e-9), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

// Who casts from which lamp this frame, a lamp's side by side, as the shader walks them. A guest is
// named by its place in the GPU's list, which it keeps.
std::vector<RelightPick> frame_pairs(Relight& r, std::span<const bake::Light> guests,
                                     std::span<const RelightFigure> figures,
                                     const uint32_t place[kRelightGuests],
                                     const FrameUniforms* seen) {
  const auto still = static_cast<uint32_t>(r.still.size());
  std::vector<RelightWish> wishes;
  std::vector<RelightRound> rounds;
  std::vector<uint8_t> here(still + kRelightGuests, 0);
  std::fill_n(here.begin(), still, uint8_t{1});
  for (size_t g = 0; g < guests.size(); g++) here[still + place[g]] = r.guest[place[g]].lit ? 0 : 1;
  for (uint32_t f = 0; f < figures.size(); f++) {
    const RelightFigure& at = figures[f];
    rounds.push_back({{at.centre[0], at.centre[1], at.centre[2]}, at.radius});
    if (at.radius <= 0) continue;
    for (uint32_t i = 0; i < still + guests.size(); i++) {
      const bool guest = i >= still;
      const bake::Light& l = guest ? guests[i - still] : r.still[i];
      if (l.kind == bake::LightKind::sun) continue;
      if (at.light != nullptr && std::find(std::begin(at.light->lamp), std::end(at.light->lamp),
                                           i) == std::end(at.light->lamp))
        continue;  // out of its sight
      if (clear_of(l.pos, at) <= 0) continue;
      double d2 = 0;
      for (int k = 0; k < 3; k++) d2 += (l.pos[k] - at.centre[k]) * (l.pos[k] - at.centre[k]);
      const double worth = brightest(l) * (guest ? 1.0f : r.level[i]) *
                           relight::lamp_fall(l, std::sqrt(d2)) * at.radius * in_cone(l, at);
      if (worth > r.settings.faint)
        wishes.push_back({f, guest ? still + place[i - still] : i, worth,
                          guest && r.guest[place[i - still]].lit, guest});
    }
  }
  const float now = seen != nullptr ? seen->time[0] : 0, gone = now - r.held_at;
  r.held_at = now;
  // A clock that jumped, or none, leaves nothing to fade over.
  const float step = seen == nullptr || gone < 0 || gone > 0.5f ? 1e3f : gone / kShadeComes;
  std::vector<RelightPick> picks = pick_relight_pairs(
      r.holds, rounds, std::move(wishes), here, r.settings.pairs_a_figure, kRelightPairs, step,
      seen != nullptr ? seen->eye : nullptr, r.settings.pairs_a_figure >= 3 ? kRelightMoving : 0);
  std::stable_sort(picks.begin(), picks.end(),
                   [](const RelightPick& a, const RelightPick& b) { return a.lamp < b.lamp; });
  return picks;
}

void stage_pairs(Relight& r, std::span<const bake::Light> guests,
                 std::span<const RelightFigure> figures, const uint32_t place[kRelightGuests],
                 const FrameUniforms* seen) {
  r.staged_ways.clear();
  r.pairs.clear();
  GpuInfo& u = info_of(r);
  GpuLamp* lamps = lamps_of(r);
  const size_t still = r.still.size();
  const bake::Light* guest_at[kRelightGuests] = {};
  for (size_t g = 0; g < guests.size(); g++) guest_at[place[g]] = &guests[g];
  constexpr uint32_t across = kRelightShadeSide / kRelightShadeTile;
  uint32_t of = relight::kNone, first = 0;  // the lamp in hand, its first pair
  for (const RelightPick& w : frame_pairs(r, guests, figures, place, seen)) {
    const bake::Light& l = w.lamp < still ? r.still[w.lamp] : *guest_at[w.lamp - still];
    const std::array<float, 3> sway =
        w.lamp < std::min(still, r.sway.size()) ? r.sway[w.lamp] : std::array<float, 3>{};
    const double eye[3] = {l.pos[0] + sway[0], l.pos[1] + sway[1], l.pos[2] + sway[2]};
    const float from[3] = {static_cast<float>(eye[0]), static_cast<float>(eye[1]),
                           static_cast<float>(eye[2])};
    const auto at = static_cast<uint32_t>(r.pairs.size());
    if (w.lamp == of && at - first >= kRelightWayPairs) continue;
    RelightPair p;
    GpuShade& s = u.shades[at];
    Cone cone;
    const float clear = clear_of(eye, figures[w.figure]);
    if (clear <= 0 || !cone_round(from, figures[w.figure], cone)) continue;
    look_through(cone, from, s, p);
    p.figure = w.figure;
    p.x = at % across * kRelightShadeTile;
    p.y = at / across * kRelightShadeTile;
    p.side = kRelightShadeTile;
    s.place[0] = static_cast<float>(p.x) / kRelightShadeSide;
    s.place[1] = static_cast<float>(p.y) / kRelightShadeSide;
    s.place[2] = static_cast<float>(p.side) / kRelightShadeSide;
    s.place[3] = w.share * clear;
    s.range[2] = sway[0];
    s.range[3] = sway[1];
    s.across[3] = sway[2];
    GpuLamp& g = w.lamp < still ? lamps[w.lamp] : u.guests[w.lamp - still];
    if (w.lamp != of) {
      of = w.lamp;
      first = at;
      r.staged_ways.resize(r.staged_ways.size() + kRelightWays, 0);
      g.shades |= at | static_cast<uint32_t>(r.staged_ways.size() / kRelightWays) << 8;
    }
    // As far beside the figure's round as the shader looks for one: relight.wgsl's `reach`, at
    // most.
    const double reach = std::clamp(l.radius / (cone.near * cone.tan), 0.02, 0.4);
    // The shader looks the way up from the lamp's own place, so a flame off it takes in more ways.
    const double wide = cone.tan * (1 + reach),
                 apart = std::hypot(double{sway[0]}, double{sway[1]}, double{sway[2]}) / cone.near;
    mark_relight_ways(std::span(r.staged_ways).last<kRelightWays>(), cone.axis,
                      wide + apart * (1 + wide * wide), 1u << (at - first));
    r.pairs.push_back(p);
  }
}

// The doors before each lamp, told to those that have any in reach. After the lamps are packed.
void stage_doors(Relight& r, std::span<const bake::Light> guests,
                 std::span<const RelightDoor> doors, const uint32_t place[kRelightGuests],
                 const FrameUniforms* seen) {
  const size_t still = r.still.size();
  r.door_asks.assign(still + kRelightGuests, nullptr);
  for (size_t i = 0; i < still; i++) r.door_asks[i] = &r.still[i];
  for (size_t g = 0; g < guests.size(); g++) r.door_asks[still + place[g]] = &guests[g];
  stage_door_ways(r.door_ways, r.door_asks, still, doors, seen != nullptr ? seen->eye : nullptr);
  GpuInfo& u = info_of(r);
  for (size_t d = 0; d < r.door_ways.doors.size(); d++) {
    std::copy_n(r.door_ways.doors[d].low, 3, u.doors[d][0]);
    std::copy_n(r.door_ways.doors[d].high, 3, u.doors[d][1]);
  }
  GpuLamp* lamps = lamps_of(r);
  for (size_t i = 0; i < std::min<size_t>(r.door_asks.size(), 0x10000 - kFirstDoorWays); i++)
    if (r.door_ways.shaded[i] != 0)
      (i < still ? lamps[i] : u.guests[i - still]).shades |=
          static_cast<uint32_t>(i + kFirstDoorWays) << 16;
}

}  // namespace

void prepare_relight(gpu::Device& device, Relight& r, std::span<const bake::Light> all_guests,
                     std::span<const RelightFigure> figures, const FrameUniforms* seen,
                     std::span<const RelightDoor> doors) {
  if (r.staged_info.empty()) {  // no world yet: nothing to light, no figure to shade
    r.pairs.clear();
    r.stats = {};
    return;
  }
  const auto guests = all_guests.first(std::min<size_t>(all_guests.size(), kRelightGuests));
  GpuInfo& u = info_of(r);
  GpuLamp* lamps = lamps_of(r);
  r.stamp++;
  if (r.stamp == 0) r.stamp = 1;
  for (size_t i = 0; i < r.still.size(); i++) lamps[i] = pack_lamp(r.still[i], r.level[i]);
  uint32_t place[kRelightGuests] = {};
  stage_relight_guests(r, guests, seen, place);
  for (size_t g = 0; g < guests.size(); g++) u.guests[place[g]] = pack_lamp(guests[g], 1);
  stage_doors(r, guests, doors, place, seen);
  stage_pairs(r, guests, figures, place, seen);
  stage_bodies(r, figures, place);
  u.sizes_c[2] = r.settings.bright;
  u.sizes_c[3] = r.settings.dark;
  r.changed = turn_relight_doors(r, doors) || r.changed;
  if (r.changed || !guests.empty()) {
    if (r.bounce_left == 0) r.bounce_sends = false;
    r.bounce_left = kBounceTail;
  }
  // A lamp held off its own level keeps its bounce: only at rest does the pass stop.
  bool off = false;
  for (const std::vector<float>* levels : {&r.level, &r.glow_level})
    for (const float l : *levels) off = off || std::fabs(l - 1) > 1e-4f;
  off = off || relight_doors_shut(r);
  off = off || (r.sky_sent && r.sky_sent->light != r.sky_built->light);
  r.stats.guests = static_cast<uint32_t>(guests.size());
  r.stats.pairs = static_cast<uint32_t>(r.pairs.size());
  // Light going round faster than an eye follows is worth nothing: past 150 frames a second a frame
  // that comes too soon after a half round goes without. A clock that stands still or went back
  // never holds it up.
  const float now = seen != nullptr ? seen->time[0] : 0;
  const bool due = now <= r.bounce_at || now - r.bounce_at >= kBounceEvery;
  r.stats.bounce = r.settings.bounce && r.bounce_left > 0 && due;
  if (r.stats.bounce) {
    r.bounce_sends = !r.bounce_sends;
    r.bounce_at = now;
  }
  u.rows[2] = r.settings.bounce && (r.bounce_left > 0 || off) ? 1 : 0;
  u.rows[3] = r.stats.guest_tiles > 0 ? 1 : 0;
  u.info[1] = r.stats.jobs;
  device.queue.WriteBuffer(r.info, 0, r.staged_info.data(), r.staged_info.size());
  if (r.settings.still_view) write_still_info(device, r);
  device.queue.WriteBuffer(r.lamps, 0, r.staged_lamps.data(), r.staged_lamps.size());
  if (!r.staged_ways.empty())
    device.queue.WriteBuffer(r.live, uint64_t{u.info[3]} * 4, r.staged_ways.data(),
                             r.staged_ways.size() * 4);
  for (const auto& [first, count] : r.door_ways.fresh)
    device.queue.WriteBuffer(
        r.live, (uint64_t{u.info[3]} + kFigureWays + uint64_t{first} * kRelightDoorWords) * 4,
        &r.door_ways.cells[size_t{first} * kRelightDoorWords],
        size_t{count} * kRelightDoorWords * 4);
  if (!r.staged_jobs.empty())
    device.queue.WriteBuffer(r.jobs, 0, r.staged_jobs.data(), r.staged_jobs.size() * 4);
  if (r.changed) {
    std::vector<float> changes(r.still.size() * 4, 0);
    for (size_t i = 0; i < r.still.size(); i++)
      for (size_t k = 0; k < 3; k++)
        changes[i * 4 + k] = static_cast<float>(r.still[i].colour[k]) * (r.level[i] - 1);
    stage_relight_gates(r, changes);
    device.queue.WriteBuffer(r.changes, 0, changes.data(), changes.size() * 4);
    // What glows and the sky send their change themselves, behind the tiles.
    std::vector<uint32_t> sent;
    sent.reserve((r.glows.size() + bake::kDomePieces) * 2);
    for (size_t g = 0; g < r.glows.size(); g++) {
      const float* e = r.glows[g].emit;
      const float more = r.glow_level[g] - 1;
      sent.push_back(halves(e[0] * more, e[1] * more));
      sent.push_back(halves(e[2] * more, 0));
    }
    for (size_t p = 0; r.sky_sent && p < r.sky_sent->light.size(); p++) {
      const std::array<float, 3>&shown = r.sky_sent->light[p], &was = r.sky_built->light[p];
      sent.push_back(halves(shown[0] - was[0], shown[1] - was[1]));
      sent.push_back(halves(shown[2] - was[2], 0));
    }
    if (!sent.empty())
      device.queue.WriteBuffer(r.sent, uint64_t{r.tiles} * 8, sent.data(), sent.size() * 4);
  }
  r.changed = false;
  if (r.stats.bounce || !r.settings.bounce) r.bounce_left = std::max(r.bounce_left - 1, 0);
}

void encode_relight(const Relight& r, const gpu::PipelineSet& pipelines, const TraceScene& trace,
                    FrameRecorder& rec, wgpu::CommandEncoder& encoder) {
  if (r.stats.jobs > 0) {
    wgpu::ComputePassEncoder pass = rec.compute(encoder, "relight.guests");
    pass.SetPipeline(pipelines.compute(r.p_guests));
    pass.SetBindGroup(0, r.guests_group);
    pass.SetBindGroup(1, trace.group);
    pass.DispatchWorkgroups(std::min(r.stats.jobs, kDispatchRow),
                            (r.stats.jobs + kDispatchRow - 1) / kDispatchRow);
    rec.current().dispatches++;
    pass.End();
  }
  if (!r.stats.bounce) return;
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "relight.bounce");
  pass.SetBindGroup(0, r.bounce_group);
  const auto each = [&](uint32_t pipeline, uint32_t count) {
    if (count == 0) return;
    pass.SetPipeline(pipelines.compute(pipeline));
    pass.DispatchWorkgroups((std::min(count, kBounceRow) + 63) / 64,
                            (count + kBounceRow - 1) / kBounceRow);
    rec.current().dispatches++;
  };
  if (r.bounce_sends) {
    each(r.p_send, r.tiles);
    each(r.p_door_lamps, r.door_tiles);
  } else {
    each(r.p_through, r.through);
    each(r.p_gather, r.nodes);
  }
  pass.End();
}

wgpu::RenderPassEncoder open_relight_shades(const Relight& r, FrameRecorder& rec,
                                            wgpu::CommandEncoder& encoder) {
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = r.shade_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 1.0f;
  wgpu::RenderPassDescriptor desc{};
  desc.label = "relight.shades";
  desc.depthStencilAttachment = &depth;
  return rec.render(encoder, desc, "relight.shades");
}

}  // namespace ge::render
