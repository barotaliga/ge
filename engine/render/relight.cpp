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
#include "relight/store.hpp"
#include "render/relight_bounce.wgsl.hpp"
#include "render/relight_guests.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
constexpr uint32_t kTileWords = 16;  // relight_types.wgsl's kRelightTileWords
constexpr uint32_t kPageSide = relight::kPoints, kRestSide = relight::kRestPoints;
constexpr uint32_t kAtlasWidth = 2048;
constexpr uint32_t kPageRow = kAtlasWidth / kPageSide, kRestRow = kAtlasWidth / kRestSide;
constexpr int kBounceTail = 12;  // frames the light goes on round after the last change
constexpr uint32_t kDispatchRow = 256, kBounceRow = 16384;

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
  float axis[4], range[4], place[4];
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
};
static_assert(sizeof(GpuInfo) == 96 + 64 * 16 + 48 * kRelightPairs + 144 * kRelightBodies,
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
  *height = std::max((count + row - 1) / row, 1u) * side;
  wgpu::Texture t = make_texture(device, label, kAtlasWidth, *height, 1, format,
                                 wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  std::vector<uint8_t> all(size_t{kAtlasWidth} * *height * 4, 0);
  for (uint32_t p = 0; p < count; p++) {
    for (uint32_t y = 0; y < side; y++) {
      const size_t to = (size_t{p / row * side + y} * kAtlasWidth + size_t{p % row} * side) * 4;
      std::memcpy(&all[to], &texels[(size_t{p} * side + y) * side * 4], size_t{side} * 4);
    }
  }
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = t;
  wgpu::TexelCopyBufferLayout lay{};
  lay.bytesPerRow = kAtlasWidth * 4;
  lay.rowsPerImage = *height;
  const wgpu::Extent3D size{kAtlasWidth, *height, 1};
  device.queue.WriteTexture(&dst, all.data(), all.size(), &lay, &size);
  return t;
}

GpuInfo& info_of(Relight& r) { return *reinterpret_cast<GpuInfo*>(r.staged_info.data()); }
GpuLamp* lamps_of(Relight& r) { return reinterpret_cast<GpuLamp*>(r.staged_lamps.data()); }

}  // namespace

void create_relight(gpu::Device& device, gpu::PipelineSet& pipelines, Relight& r,
                    const wgpu::BindGroupLayout& trace, const RelightSettings& settings) {
  r.settings = settings;
  r.settings.max_guest_tiles = std::min(settings.max_guest_tiles, 65535u);
  r.layout = make_layout(
      device, "relight",
      {Slot::uniform, Slot::storage_shade, Slot::storage_shade, Slot::storage_shade, Slot::texture,
       Slot::texture, Slot::texture, Slot::texture, Slot::depth, Slot::sampler, Slot::compare},
      wgpu::ShaderStage::Fragment);
  r.guests_layout =
      make_layout(device, "relight.guests",
                  {Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::storage_read,
                   Slot::storage_read, Slot::storage, Slot::storage, Slot::store_rgba8},
                  wgpu::ShaderStage::Compute);
  r.bounce_layout =
      make_layout(device, "relight.bounce",
                  {Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::storage_read,
                   Slot::storage_read, Slot::storage_read, Slot::storage, Slot::storage},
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
  r.bounce_left = 0;
  r.changed = true;
  // The book: the sheets' tables, then the tiles.
  std::vector<uint32_t> book(field.table);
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
  r.live = make_buffer(device, "relight.live", (uint64_t{r.tiles} + r.nodes) * 8 + 16,
                       BU::Storage | BU::CopySrc);
  r.means = make_buffer(device, "relight.means", uint64_t{r.tiles} * 16 + 16, BU::Storage);
  r.sent = make_buffer(device, "relight.sent", uint64_t{r.tiles} * 8 + 16, BU::Storage);
  r.jobs =
      make_buffer(device, "relight.jobs", uint64_t{r.settings.max_guest_tiles} * 8, BU::Storage);
  r.changes = make_buffer(device, "relight.changes", lamps.size() * 16 + 16, BU::Storage);
  r.lamps = make_buffer(device, "relight.lamps", (lamps.size() + 1) * sizeof(GpuLamp), BU::Storage);
  r.info = make_buffer(device, "relight.info", sizeof(GpuInfo), BU::Uniform);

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
      device, "relight.guest_pages", kAtlasWidth, guest_h, 1, wgpu::TextureFormat::RGBA8Unorm,
      wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::StorageBinding);

  r.staged_info.assign(sizeof(GpuInfo), 0);
  r.staged_lamps.assign((lamps.size() + 1) * sizeof(GpuLamp), 0);
  GpuInfo& u = info_of(r);
  u.counts[0] = r.tiles;
  u.counts[1] = r.nodes;
  u.counts[2] = first_tile;
  u.rows[0] = kPageRow;
  u.rows[1] = kRestRow;
  u.info[0] = r.tiles * 2;
  u.info[2] = static_cast<uint32_t>(lamps.size());
  u.sizes_a[0] = 1.0f / kAtlasWidth;
  u.sizes_a[1] = 1.0f / static_cast<float>(pages_h);
  u.sizes_a[2] = 1.0f / kAtlasWidth;
  u.sizes_a[3] = 1.0f / static_cast<float>(rest_h);
  u.sizes_b[0] = 1.0f / kAtlasWidth;
  u.sizes_b[1] = kRelightShadeSide;
  u.sizes_b[2] = u.sizes_b[3] = 1.0f / kRelightShadeSide;
  u.sizes_c[0] = static_cast<float>(kAtlasWidth) / static_cast<float>(guest_h);
  u.sizes_c[1] = static_cast<float>(field.spacing);

  wgpu::SamplerDescriptor sd{};
  sd.label = "relight.linear";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  const wgpu::Sampler linear = device.device.CreateSampler(&sd);
  sd.label = "relight.compare";
  sd.compare = wgpu::CompareFunction::LessEqual;
  const wgpu::Sampler compare = device.device.CreateSampler(&sd);
  r.group =
      make_group(device, "relight", r.layout,
                 {r.info, r.book, r.lamps, r.live, r.pages.CreateView(), r.rest.CreateView(),
                  r.lean.CreateView(), r.guest_pages.CreateView(), r.shade_view, linear, compare});
  r.guests_group = make_group(
      device, "relight.guests", r.guests_layout,
      {r.info, r.jobs, r.grounds, r.sheets, r.book, r.live, r.means, r.guest_pages.CreateView()});
  r.bounce_group =
      make_group(device, "relight.bounce", r.bounce_layout,
                 {r.info, r.grounds, r.book, r.changes, r.means, r.links, r.live, r.sent});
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

void set_relight_levels(Relight& r, std::span<const float> levels) {
  for (size_t i = 0; i < r.level.size(); i++) {
    const float to = i < levels.size() ? levels[i] : 1.0f;
    if (std::fabs(to - r.level[i]) > 1e-4f) r.changed = true;
    r.level[i] = to;
  }
}

namespace {

// The mark on a job whose tile the frame doesn't show: only its bounce is wanted, so few rays do
// (relight_guests.wgsl's kUnseen).
constexpr uint32_t kUnseen = 1u << 31;

bool round_in_view(const Relight::Round& o, const FrameUniforms& seen) {
  const float x = o.c[0] - seen.eye[0], y = o.c[1] - seen.eye[1], z = o.c[2] - seen.eye[2];
  for (const auto& p : seen.planes)
    if (p[0] * x + p[1] * y + p[2] * z + p[3] < -o.r) return false;
  return true;
}

// The tiles each guest reaches, four guests a tile at most (the first four, the strongest): those
// `seen` shows first, since the list is capped.
void stage_jobs(Relight& r, std::span<const bake::Light> guests, const FrameUniforms* seen) {
  r.staged_jobs.clear();
  r.staged_unseen.clear();
  if (guests.empty()) return;
  const uint32_t most = r.settings.max_guest_tiles;
  for (uint32_t t = 0; t < r.tiles; t++) {
    const Relight::Round& o = r.rounds[t];
    uint32_t names = 0xffffu, got = 0;
    for (uint32_t g = 0; g < guests.size() && got < 4; g++) {
      const bake::Light& l = guests[g];
      const auto x = static_cast<float>(l.pos[0]), y = static_cast<float>(l.pos[1]),
                 z = static_cast<float>(l.pos[2]);
      if (x * o.n[0] + y * o.n[1] + z * o.n[2] <= o.d) continue;  // behind the wall's face
      const float dx = x - o.c[0], dy = y - o.c[1], dz = z - o.c[2];
      const float d2 = dx * dx + dy * dy + dz * dz;
      const float reach = static_cast<float>(l.reach) + o.r;
      if (l.reach > 0 && d2 >= reach * reach) continue;
      const double near = std::max(std::sqrt(static_cast<double>(d2)) - o.r, 0.0);
      if (brightest(l) * relight::lamp_fall(l, near) < r.settings.faint) continue;
      names = (names & ~(15u << (got * 4))) | g << (got * 4);
      got++;
    }
    if (got == 0) continue;
    const bool shown = seen == nullptr || round_in_view(o, *seen);
    std::vector<uint32_t>& to = shown ? r.staged_jobs : r.staged_unseen;
    to.push_back(shown ? t : t | kUnseen);
    to.push_back(names);
    if (r.staged_jobs.size() >= size_t{most} * 2) return;
  }
  const size_t room = size_t{most} * 2 - r.staged_jobs.size();
  const auto rest = static_cast<std::ptrdiff_t>(std::min(room, r.staged_unseen.size()));
  r.staged_jobs.insert(r.staged_jobs.end(), r.staged_unseen.begin(),
                       r.staged_unseen.begin() + rest);
}

struct Wish {
  uint32_t figure, lamp;  // lamp: past the still ones a guest
  double worth;
};

// The two ways across a cone's axis `a`, as relight.wgsl takes them: from a turned copy of the axis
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

// A tight cone from a lamp round a figure.
struct Cone {
  double axis[3], u[3], v[3];
  double tan, near, far;
};

bool cone_round(const float from[3], const RelightFigure& f, Cone& c) {
  const double way[3] = {double{f.centre[0]} - from[0], double{f.centre[1]} - from[1],
                         double{f.centre[2]} - from[2]};
  const double round = double{f.radius} * f.radius,
               apart = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
  if (apart < round * 1.1025) return false;  // the lamp is inside it
  const double d = std::sqrt(apart);
  std::transform(way, way + 3, c.axis, [d](double x) { return x / d; });
  ways_across(c.axis, c.u, c.v);
  c.tan = f.radius / std::sqrt(apart - round) * 1.03;  // a texel's room past its outline
  c.near = std::max(d - f.radius, 0.02);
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
  for (size_t k = 0; k < 3; k++) s.axis[k] = static_cast<float>(c.axis[k]);
  s.axis[3] = static_cast<float>(c.tan);
  s.range[0] = static_cast<float>(c.near);
  s.range[1] = static_cast<float>(c.far);
}

void stage_bodies(Relight& r, std::span<const RelightFigure> figures) {
  GpuInfo& u = info_of(r);
  for (size_t f = 0; f < std::min<size_t>(figures.size(), kRelightBodies); f++) {
    GpuBody& b = u.bodies[f];
    const relight::BodyLight none;
    const relight::BodyLight& l = figures[f].light != nullptr ? *figures[f].light : none;
    for (size_t i = 0; i < relight::kBodyLamps; i++) {
      b.lamps[i] = l.lamp[i];
      b.seen[i] = 0;
      for (size_t h = 0; h < 3; h++) b.seen[i] |= byte_of(l.seen[i][h]) << (8 * h);
    }
    b.place[0] = l.middle;
    b.place[1] = 1 / std::max(l.half, 0.01f);
    b.place[2] = l.gain;
    for (size_t way = 0; way < 6; way++)
      for (size_t k = 0; k < 3; k++) b.cube[way][k] = l.cube[way][k];
  }
}

void stage_pairs(Relight& r, std::span<const bake::Light> guests,
                 std::span<const RelightFigure> figures) {
  r.pairs.clear();
  GpuInfo& u = info_of(r);
  GpuLamp* lamps = lamps_of(r);
  const size_t still = r.still.size();
  std::vector<Wish> wishes, mine;
  for (uint32_t f = 0; f < figures.size(); f++) {
    mine.clear();
    const relight::BodyLight* own = figures[f].light;
    for (uint32_t i = 0; i < still + guests.size(); i++) {
      const bake::Light& l = i < still ? r.still[i] : guests[i - still];
      if (l.kind == bake::LightKind::sun) continue;
      if (own != nullptr &&
          std::find(std::begin(own->lamp), std::end(own->lamp), i) == std::end(own->lamp))
        continue;  // out of its sight
      double d2 = 0;
      for (int k = 0; k < 3; k++) {
        const double x = l.pos[k] - figures[f].centre[k];
        d2 += x * x;
      }
      const double worth = brightest(l) * (i < still ? r.level[i] : 1.0f) *
                           relight::lamp_fall(l, std::sqrt(d2)) * figures[f].radius;
      if (worth > r.settings.faint) mine.push_back({f, i, worth});
    }
    const size_t keep = std::min<size_t>(mine.size(), r.settings.pairs_a_figure);
    std::partial_sort(mine.begin(), mine.begin() + static_cast<std::ptrdiff_t>(keep), mine.end(),
                      [](const Wish& a, const Wish& b) { return a.worth > b.worth; });
    wishes.insert(wishes.end(), mine.begin(), mine.begin() + static_cast<std::ptrdiff_t>(keep));
  }
  std::stable_sort(wishes.begin(), wishes.end(),
                   [](const Wish& a, const Wish& b) { return a.worth > b.worth; });
  if (wishes.size() > kRelightPairs) wishes.resize(kRelightPairs);
  // A lamp's pairs side by side, as the shader walks them.
  std::stable_sort(wishes.begin(), wishes.end(),
                   [](const Wish& a, const Wish& b) { return a.lamp < b.lamp; });
  constexpr uint32_t across = kRelightShadeSide / kRelightShadeTile;
  for (const Wish& w : wishes) {
    const bake::Light& l = w.lamp < still ? r.still[w.lamp] : guests[w.lamp - still];
    const float from[3] = {static_cast<float>(l.pos[0]), static_cast<float>(l.pos[1]),
                           static_cast<float>(l.pos[2])};
    const auto at = static_cast<uint32_t>(r.pairs.size());
    RelightPair p;
    GpuShade& s = u.shades[at];
    Cone cone;
    if (!cone_round(from, figures[w.figure], cone)) continue;
    look_through(cone, from, s, p);
    p.figure = w.figure;
    p.x = at % across * kRelightShadeTile;
    p.y = at / across * kRelightShadeTile;
    p.side = kRelightShadeTile;
    s.place[0] = static_cast<float>(p.x) / kRelightShadeSide;
    s.place[1] = static_cast<float>(p.y) / kRelightShadeSide;
    s.place[2] = static_cast<float>(p.side) / kRelightShadeSide;
    s.place[3] = 0;
    GpuLamp& g = w.lamp < still ? lamps[w.lamp] : u.guests[w.lamp - still];
    if (g.shades == 0) g.shades = at;
    g.shades += 1u << 16;
    r.pairs.push_back(p);
  }
}

}  // namespace

void prepare_relight(gpu::Device& device, Relight& r, std::span<const bake::Light> all_guests,
                     std::span<const RelightFigure> figures, const FrameUniforms* seen) {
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
  for (size_t g = 0; g < guests.size(); g++) u.guests[g] = pack_lamp(guests[g], 1);
  stage_jobs(r, guests, seen);
  stage_pairs(r, guests, figures);
  stage_bodies(r, figures);
  u.sizes_c[2] = r.settings.bright;
  u.sizes_c[3] = r.settings.dark;
  if (r.changed || !guests.empty()) r.bounce_left = kBounceTail;
  // A lamp held off its own level keeps its bounce: only at rest does the pass stop.
  bool off = false;
  for (const float l : r.level) off = off || std::fabs(l - 1) > 1e-4f;
  r.stats = {static_cast<uint32_t>(guests.size()), static_cast<uint32_t>(r.staged_jobs.size() / 2),
             static_cast<uint32_t>(r.pairs.size()), r.settings.bounce && r.bounce_left > 0};
  u.counts[3] = r.stamp;
  u.rows[2] = r.settings.bounce && (r.bounce_left > 0 || off) ? 1 : 0;
  u.rows[3] = r.stats.jobs > 0 ? static_cast<uint32_t>(guests.size()) : 0;
  u.info[1] = r.stats.jobs;
  device.queue.WriteBuffer(r.info, 0, r.staged_info.data(), r.staged_info.size());
  device.queue.WriteBuffer(r.lamps, 0, r.staged_lamps.data(), r.staged_lamps.size());
  if (!r.staged_jobs.empty())
    device.queue.WriteBuffer(r.jobs, 0, r.staged_jobs.data(), r.staged_jobs.size() * 4);
  if (r.changed) {
    std::vector<float> changes(r.still.size() * 4 + 4, 0);
    for (size_t i = 0; i < r.still.size(); i++)
      for (size_t k = 0; k < 3; k++)
        changes[i * 4 + k] = static_cast<float>(r.still[i].colour[k]) * (r.level[i] - 1);
    device.queue.WriteBuffer(r.changes, 0, changes.data(), changes.size() * 4);
  }
  r.changed = false;
  if (r.bounce_left > 0) r.bounce_left--;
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
  auto spread = [&](wgpu::ComputePassEncoder& pass, uint32_t count) {
    pass.DispatchWorkgroups((std::min(count, kBounceRow) + 63) / 64,
                            (count + kBounceRow - 1) / kBounceRow);
    rec.current().dispatches++;
  };
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "relight.bounce");
  pass.SetBindGroup(0, r.bounce_group);
  pass.SetPipeline(pipelines.compute(r.p_send));
  spread(pass, r.tiles);
  pass.SetPipeline(pipelines.compute(r.p_gather));
  spread(pass, r.nodes);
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
