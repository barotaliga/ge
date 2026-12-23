// Morph meshes drawn: the upload of every model's frames, coordinates, triangles and skin (the
// atlas), the ramps, the draws staged a frame relative to the eye, and the pass.
//
// ge:summary Morph meshes: the upload, the skin atlas, the ramps, the staged draws, the passes
// ge:keywords render morph upload atlas shelf-pack ramps tint draws pipeline pose_morph
// ge:keywords morph_texel pack_morph_atlas ramp_from warp_vertex warp_field warp_cut pack_warp
// ge:keywords self-shadow part-on-part own-shadow deal_self_shadows encode_morph_shadows
// ge:keywords dissolve value-noise fold_normal unfold_normal octahedron pack_morph_vertex
// ge:skill render
// ge:test tests/render_morph_test.cpp
#include "render/morph.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>
#include <new>
#include <numeric>

#include "core/output.hpp"
#include "core/parallel.hpp"
#include "core/quat.hpp"
#include "core/size.hpp"
#include "render/material_maps.hpp"
#include "render/morph.wgsl.hpp"
#include "render/room_probe.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

// The bands a load's parts are cut into: more than the workers, since the parts differ in size.
// What a module's pipelines start from: the living light's vs_shade is render/morph_living.cpp's.
constexpr std::array<std::string_view, 2> kDrawn = {"vs_main", "fs_main"};
constexpr std::array<std::string_view, 3> kPlain = {"vs_main", "fs_main", "vs_self"};
constexpr size_t kLoadBands = 32;

// The self-shadow pass's culling: the faces turned toward the light, by the engine's winding.
constexpr wgpu::CullMode kSelfCull = wgpu::CullMode::Back;

// morph.wgsl's Model.
struct GpuModel {
  uint32_t first_vertex, vertex_count, first_index, first_uv;
  uint32_t rect[4];
  float glow[4];  // the emissive picture's strength; how much of the room it reflects
};
static_assert(sizeof(GpuModel) == 48, "match morph.wgsl's Model");

// morph.wgsl's Draw.
struct GpuDraw {
  float now_place[4];
  float now_rotation[4];
  float last_place[4];
  float last_rotation[4];
  uint32_t frames[4];
  float blends[4];
  uint32_t info[4];
  float ambient[4];
  float shade[4];
  float shade_dir[4];
  float warp[16];      // render/wgsl/warp.wgsl's Warp
  float burn[4];       // charred, embers, etched, seed
  uint32_t skin[4];    // the model whose skin it wears
  float flat[4];       // a shadow: the floor's height from the eye, the lean, 1
  float cut[4];        // a level cut: its height from the eye, 0, 0, 1
  float self_box[4];   // its own shadow: the sphere's centre from the eye, its radius, m
  float self_tile[4];  // its own shadow: the tile (-1: none), the share; the figure + 1; 0
  float blood[kMorphWounds * 8];  // a wound two vec4: at, size; run, wet, seed, 0
};
static_assert(sizeof(GpuDraw) == 320 + kMorphWounds * 32, "match morph.wgsl's Draw");

// The sphere round every frame of `m` (the middle of their box, the farthest vertex), its frame.
void bound_model(const MorphModel& m, float out[4]) {
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  bool any = false;
  for (const std::vector<float>& f : m.positions) {
    for (size_t i = 0; i + 2 < f.size(); i += 3) {
      for (int k = 0; k < 3; ++k) {
        lo[k] = any ? std::min(lo[k], f[i + k]) : f[i + k];
        hi[k] = any ? std::max(hi[k], f[i + k]) : f[i + k];
      }
      any = true;
    }
  }
  for (int k = 0; k < 3; ++k) out[k] = 0.5f * (lo[k] + hi[k]);
  double r2 = 0;
  for (const std::vector<float>& f : m.positions) {
    for (size_t i = 0; i + 2 < f.size(); i += 3) {
      double d2 = 0;
      for (int k = 0; k < 3; ++k) d2 += double(f[i + k] - out[k]) * double(f[i + k] - out[k]);
      r2 = std::max(r2, d2);
    }
  }
  // A whisker over the farthest vertex, so no point of it lies on the tile's edge.
  out[3] = static_cast<float>(std::sqrt(r2)) * 1.01f + 1e-3f;
}

// wgsl/warp.wgsl's `warp_hash` and `warp_noise`: a lattice of hashed values, blended smoothly.
float cell_hash(int32_t x, int32_t y, int32_t z) {
  uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(y) * 0xd8163841u ^
               static_cast<uint32_t>(z) * 0xcb1ab31fu;
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  h ^= h >> 16;
  return static_cast<float>(h >> 8) / 16777216.0f;
}

float value_noise(float x, float y, float z) {
  const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const int32_t ix = static_cast<int32_t>(fx), iy = static_cast<int32_t>(fy),
                iz = static_cast<int32_t>(fz);
  const float ux = x - fx, uy = y - fy, uz = z - fz;
  const float sx = ux * ux * (3 - 2 * ux), sy = uy * uy * (3 - 2 * uy), sz = uz * uz * (3 - 2 * uz);
  auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
  float face[2];
  for (int k = 0; k < 2; ++k) {
    const float a = lerp(cell_hash(ix, iy, iz + k), cell_hash(ix + 1, iy, iz + k), sx);
    const float b = lerp(cell_hash(ix, iy + 1, iz + k), cell_hash(ix + 1, iy + 1, iz + k), sx);
    face[k] = lerp(a, b, sy);
  }
  return lerp(face[0], face[1], sz);
}

float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

float smooth01(float lo, float hi, float v) {
  const float t = clamp01((v - lo) / (hi - lo));
  return t * t * (3 - 2 * t);
}

uint32_t clamp_frame(const MorphModel& m, uint32_t f) {
  const uint32_t n = static_cast<uint32_t>(m.positions.size());
  return f < n ? f : n - 1;
}

}  // namespace

float wound_cover(const MorphWound& w, const float rest[3]) {
  if (w.size <= 0) return 0;
  const float d[3] = {rest[0] - w.at[0], rest[1] - w.at[1], rest[2] - w.at[2]};
  // The soaked patch: round the wound, its edge ragged by noise fixed to the skin.
  const float n = value_noise(rest[0] * 14 + w.seed * 41, rest[1] * 14, rest[2] * 14);
  const float r = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / w.size;
  float cover = 1 - smooth01(0.7f, 1.0f, r + (n - 0.5f) * 0.5f);
  // The runs: down from the wound (-y), a main stream and a thinner one beside it, narrowing as
  // they go, wandering, ending in a round bead at `run`.
  const float below = -d[1];
  if (w.run > 0 && below > 0 && below < w.run + w.size * 0.3f) {
    for (int k = 0; k < 2; ++k) {
      const float share = k == 0 ? 1.0f : 0.55f;
      const float reach = w.run * (k == 0 ? 1.0f : 0.7f);
      const float side = k == 0 ? 0.0f : w.size * 0.55f;
      const float wx = (value_noise(below * 7, w.seed * 13 + static_cast<float>(k) * 5, 1) - 0.5f) *
                           w.size * 0.7f +
                       side * (w.seed - 0.5f > 0 ? 1.0f : -1.0f);
      const float wz = (value_noise(below * 7, w.seed * 13 + static_cast<float>(k) * 5, 7) - 0.5f) *
                       w.size * 0.7f;
      const float lx = d[0] - wx, lz = d[2] - wz;
      const float lat = std::sqrt(lx * lx + lz * lz);
      const float width = w.size * 0.5f * share * (1 - 0.5f * clamp01(below / reach)) + 0.004f;
      float stream = 1 - smooth01(width * 0.6f, width, lat);
      // The end: a bead a little wider than the stream just above it.
      const float past = below - reach;
      const float bead = width * 1.3f;
      if (past > 0) stream = 1 - smooth01(bead * 0.6f, bead, std::sqrt(lat * lat + past * past));
      cover = std::max(cover, stream);
    }
  }
  return cover;
}

uint32_t ramp_from(TintRamps& ramps, const float colour[3]) {
  const uint32_t row = ramps.rows();
  for (uint32_t s = 0; s < kTintSteps; ++s) {
    // Step 0 half again as bright as the colour (toward white), step 15 near black.
    const float f = 1.5f * static_cast<float>(kTintSteps - 1 - s) / (kTintSteps - 1) + 0.06f;
    for (int k = 0; k < 3; ++k) {
      const float c = colour[k];
      const float v = f <= 1 ? c * f : c + (1 - c) * (f - 1) * 0.6f;
      ramps.rgb.push_back(v);
    }
  }
  return row;
}

bool pack_morph_atlas(std::span<const MorphModel> models, std::vector<AtlasRect>& rects) {
  rects.assign(models.size(), AtlasRect{});
  std::vector<size_t> order(models.size());
  std::iota(order.begin(), order.end(), size_t{0});
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
    return models[a].skin.height > models[b].skin.height;
  });
  uint32_t x = 0, y = 0, shelf = 0;
  for (size_t i : order) {
    const MorphSkin& s = models[i].skin;
    const uint32_t w = s.width < 1 ? 1 : s.width, h = s.height < 1 ? 1 : s.height;
    if (w > kMorphAtlasSize) return false;
    if (x + w > kMorphAtlasSize) {
      x = 0;
      y += shelf + 1;
      shelf = 0;
    }
    if (y + h > kMorphAtlasSize) return false;
    rects[i] = {x, y, w, h};
    x += w + 1;
    shelf = h > shelf ? h : shelf;
  }
  return true;
}

void pose_morph(const MorphModel& model, uint32_t a, uint32_t b, float t,
                std::vector<float>& positions, std::vector<float>& normals) {
  a = clamp_frame(model, a);
  b = clamp_frame(model, b);
  const size_t n = model.positions[a].size();
  positions.resize(n);
  normals.resize(n);
  const std::vector<float>&pa = model.positions[a], &pb = model.positions[b];
  const std::vector<float>&na = model.normals[a], &nb = model.normals[b];
  for (size_t i = 0; i < n; i += 3) {
    float len2 = 0;
    for (size_t k = 0; k < 3; ++k) {
      positions[i + k] = pa[i + k] + (pb[i + k] - pa[i + k]) * t;
      normals[i + k] = na[i + k] + (nb[i + k] - na[i + k]) * t;
      len2 += normals[i + k] * normals[i + k];
    }
    const float len = std::sqrt(len2);
    for (size_t k = 0; k < 3; ++k) normals[i + k] /= len > 1e-6f ? len : 1e-6f;
  }
}

void morph_texel(const MorphSkin& skin, const TintRamps& ramps, const uint32_t tint[2], uint32_t x,
                 uint32_t y, float rgb[3], float* glow) {
  const size_t i = static_cast<size_t>(y) * skin.width + x;
  const uint8_t mark = skin.marks.empty() ? kMarkPlain : skin.marks[i];
  const uint32_t region = mark >> 6;
  if (glow) *glow = 0;
  if (region != 0) {
    const uint32_t row = tint[region == 2 ? 1 : 0];
    const size_t at = (static_cast<size_t>(row) * kTintSteps + (mark & 15u)) * 3;
    for (int k = 0; k < 3; ++k) rgb[k] = ramps.rgb[at + static_cast<size_t>(k)];
    return;
  }
  for (int k = 0; k < 3; ++k)
    rgb[k] = assets::srgb_to_linear(skin.rgba[i * 4 + static_cast<size_t>(k)]);
  if (glow && mark == kMarkGlow) *glow = 1;
}

void warp_vertex(const MorphWarp& w, float time_s, const float v[3], float out[3]) {
  const float g = 1 - clamp01(w.shown);
  if (g <= 0 || (w.pinch <= 0 && w.shimmer <= 0)) {
    for (int k = 0; k < 3; ++k) out[k] = v[k];
    return;
  }
  // Pinched toward the upright line and stretched up from the feet: a column.
  const float gg = g * g * w.pinch, pinch = 1 - 0.8f * gg, stretch = 1 + 0.6f * gg;
  // Bands that climb it, a few centimetres across at the most.
  const float amp = 0.06f * g * w.shimmer, ph = v[1] * 20 - time_s * 12 + w.seed;
  out[0] = v[0] * pinch + amp * std::sin(ph);
  out[1] = w.low + (v[1] - w.low) * stretch;
  out[2] = v[2] * pinch + amp * std::sin(ph * 1.31f + 1.7f);
}

float warp_field(const MorphWarp& w, const float local[3], float along) {
  const float span = std::max(w.high - w.low, 1e-3f);
  const float up = clamp01((along - w.low) / span);
  const float n = 0.65f * value_noise(local[0] * 14 + w.seed, local[1] * 14, local[2] * 14) +
                  0.35f * value_noise(local[0] * 31, local[1] * 31 + w.seed, local[2] * 31 + 17);
  // The noise's values gather round a half: spread to 0..1, so the first flecks come early.
  return 0.6f * clamp01((n - 0.2f) / 0.6f) + 0.4f * (1 - up);
}

bool warp_cut(const MorphWarp& w, const float local[3], float along, float* edge) {
  const float s = clamp01(w.shown);
  *edge = 0;
  if (s >= 1) return true;
  const float f = warp_field(w, local, along);
  const float cut = s * (1 + kWarpEdge);
  if (f >= cut) return false;
  *edge = clamp01(1 - (cut - f) / kWarpEdge);
  return true;
}

uint32_t fold_normal(const float n[3]) {
  const float sum = std::fabs(n[0]) + std::fabs(n[1]) + std::fabs(n[2]);
  float x = sum > 0 ? n[0] / sum : 0, y = sum > 0 ? n[1] / sum : 0;
  if (n[2] < 0) {  // the lower half folded over the diagonals
    const float fx = (1 - std::fabs(y)) * (x >= 0 ? 1.0f : -1.0f);
    const float fy = (1 - std::fabs(x)) * (y >= 0 ? 1.0f : -1.0f);
    x = fx;
    y = fy;
  }
  auto snorm = [](float v) {
    const double c = double{std::clamp(v, -1.0f, 1.0f) * 32767.0f};
    // Halves away from zero, as std::lround, without its call: a load folds a million of them. The
    // sum is exact in a double; no number (a face with no area) reads as 0.
    const int32_t i = c == c ? static_cast<int32_t>(c + (c < 0 ? -0.5 : 0.5)) : 0;
    return static_cast<uint32_t>(static_cast<uint16_t>(static_cast<int16_t>(i)));
  };
  return snorm(x) | (snorm(y) << 16);
}

void unfold_normal(uint32_t word, float n[3]) {
  auto unsnorm = [](uint32_t h) {
    return std::max(static_cast<float>(static_cast<int16_t>(static_cast<uint16_t>(h))) / 32767.0f,
                    -1.0f);
  };
  float x = unsnorm(word & 0xffffu), y = unsnorm(word >> 16);
  const float z = 1 - std::fabs(x) - std::fabs(y);
  const float t = std::max(-z, 0.0f);
  x += x >= 0 ? -t : t;
  y += y >= 0 ? -t : t;
  const float len = std::sqrt(x * x + y * y + z * z);
  n[0] = x / len;
  n[1] = y / len;
  n[2] = z / len;
}

void pack_morph_vertex(const float position[3], const float normal[3], uint32_t out[4]) {
  std::memcpy(out, position, 3 * sizeof(float));
  out[3] = fold_normal(normal);
}

void pack_warp(const MorphWarp& w, float out[16]) {
  const float v[16] = {w.shown,   w.low,    w.high,    w.seed,    w.axis[0], w.axis[1],
                       w.axis[2], w.pinch,  w.edge[0], w.edge[1], w.edge[2], w.shimmer,
                       w.ash[0],  w.ash[1], w.ash[2],  0};
  std::memcpy(out, v, sizeof v);
}

namespace {

// The skin's colour as a picture, and where it has no emissive picture its glowing texels' colour
// in `glow` (empty: none glows).
assets::Image colour_of(const MorphSkin& s, assets::Image& glow) {
  assets::Image out;
  out.width = static_cast<int>(s.width);
  out.height = static_cast<int>(s.height);
  out.rgba = s.rgba;
  const bool any = std::find(s.marks.begin(), s.marks.end(), kMarkGlow) != s.marks.end();
  if (!any || !s.emissive.rgba.empty()) return out;
  glow = out;
  for (size_t i = 0; i < s.marks.size(); ++i)
    if (s.marks[i] != kMarkGlow) std::fill_n(&glow.rgba[i * 4], 3, uint8_t{0});
  return out;
}

// Each skin's material pictures and what a draw wearing it binds.
void upload_materials(gpu::Device& device, Morph& morph, std::span<const MorphModel> models) {
  morph.material_maps.assign(models.size(), nullptr);
  morph.material_views.assign(models.size(), nullptr);
  morph.materials.assign(models.size(), nullptr);
  bool any = false;
  for (size_t m = 0; m < models.size(); ++m) {
    const MorphSkin& s = models[m].skin;
    if (!s.has_material()) continue;
    assets::Image glow;
    const assets::Image colour = colour_of(s, glow);
    const MaterialMaps maps =
        pack_material_maps({&colour, &s.normal, &s.surface, glow.rgba.empty() ? &s.emissive : &glow,
                            s.rough, s.metal});
    if (maps.levels.empty()) continue;
    morph.material_maps[m] =
        make_material_texture(device, "morph.material", maps, morph.material_views[m]);
    any = true;
  }
  if (!any) return;
  morph.material_layout =
      make_layout(device, "morph.material", {Slot::texture_array, Slot::sampler, Slot::cube},
                  wgpu::ShaderStage::Fragment);
  morph.material_sampler = material_sampler(device);
  morph.no_room = make_blank_cube(device, "morph.no-room", morph.no_room_view);
  set_morph_probe(device, morph, nullptr);
}

}  // namespace

MorphPacked pack_morph_models(std::span<const MorphModel> models, std::span<const AtlasRect> rects,
                              size_t workers) {
  MorphPacked out;
  // Where each model's and each frame's part begins, so every part is written on its own.
  struct Frame {
    uint32_t model, frame;
    size_t word;
  };
  std::vector<Frame> frames;
  uint32_t uvs = 0, indices = 0;
  for (size_t m = 0; m < models.size(); ++m) {
    const MorphModel& mm = models[m];
    const uint32_t n = mm.vertex_count();
    out.first.push_back({static_cast<uint32_t>(out.vertex_words / 4), indices, uvs});
    for (size_t f = 0; f < mm.positions.size(); ++f) {
      frames.push_back({static_cast<uint32_t>(m), static_cast<uint32_t>(f), out.vertex_words});
      out.vertex_words += size_t{n} * 4;
    }
    uvs += n;
    indices += static_cast<uint32_t>(mm.indices.size());
    out.atlas_h = std::max(out.atlas_h, rects[m].y + rects[m].h);
  }
  out.vertices = std::make_unique_for_overwrite<uint32_t[]>(out.vertex_words);
  out.uvs.assign(size_t{uvs} * 2, 0);
  out.indices.resize(indices);
  out.atlas.reset(static_cast<uint8_t*>(std::calloc(out.atlas_bytes(), 1)));
  if (out.atlas == nullptr) throw std::bad_alloc();
  // More bands than workers: models and frames differ in size, and a thread takes the next left.
  const size_t bands = workers <= 1 ? 1 : kLoadBands;
  core::parallel_bands(frames.size(), bands, [&](size_t from, size_t to) {
    for (size_t i = from; i < to; ++i) {
      const MorphModel& mm = models[frames[i].model];
      const float* p = mm.positions[frames[i].frame].data();
      const float* q = mm.normals[frames[i].frame].data();
      uint32_t* w = out.vertices.get() + frames[i].word;
      for (uint32_t v = 0, n = mm.vertex_count(); v < n; ++v, p += 3, q += 3, w += 4)
        pack_morph_vertex(p, q, w);
    }
  });
  core::parallel_bands(models.size(), bands, [&](size_t from, size_t to) {
    for (size_t m = from; m < to; ++m) {
      const MorphModel& mm = models[m];
      const size_t n = mm.vertex_count();
      if (mm.uv.size() >= n * 2)
        std::copy_n(mm.uv.begin(), n * 2, out.uvs.begin() + size_t{out.first[m].uv} * 2);
      std::copy(mm.indices.begin(), mm.indices.end(), out.indices.begin() + out.first[m].index);
      // The skin's colour, its marks in alpha.
      const MorphSkin& s = mm.skin;
      for (uint32_t y = 0; y < s.height; ++y) {
        const size_t row = size_t{y} * s.width;
        const uint8_t* src = s.rgba.data() + row * 4;
        const uint8_t* mark = s.marks.empty() ? nullptr : s.marks.data() + row;
        uint8_t* dst =
            &out.atlas[(size_t{rects[m].y + y} * kMorphAtlasSize + rects[m].x) * size_t{4}];
        std::memcpy(dst, src, size_t{s.width} * 4);
        for (uint32_t x = 0; x < s.width; ++x)
          dst[size_t{x} * 4 + 3] = mark == nullptr ? kMarkPlain : mark[x];
      }
    }
  });
  return out;
}

void add_morph_draws(gpu::Device& device, gpu::PipelineSet& pipelines, std::string_view label,
                     const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout,
                     uint32_t* solid, uint32_t* blend) {
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[1].format = kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed z
  wgpu::RenderPipelineDescriptor desc{};
  const std::string first = std::string(label) + ".draw", second = std::string(label) + ".blend";
  desc.label = std::string_view(first);
  desc.layout = layout;
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.frontFace = wgpu::FrontFace::CW;
  desc.primitive.cullMode = wgpu::CullMode::Back;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  *solid = pipelines.add_render(device, desc);
  // The blended draws: over what is behind them by their alpha (the HDR target's own alpha kept),
  // no depth and no motion written.
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::SrcAlpha,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  colours[0].blend = &over;
  colours[1].writeMask = wgpu::ColorWriteMask::None;
  depth.depthWriteEnabled = false;
  desc.label = std::string_view(second);
  *blend = pipelines.add_render(device, desc);
}

bool create_morph(gpu::Device& device, gpu::PipelineSet& pipelines, Morph& morph,
                  const wgpu::BindGroupLayout& frame, std::span<const MorphModel> models,
                  const TintRamps& ramps, uint32_t slot_count) {
  std::vector<AtlasRect> rects;
  if (models.empty() || !pack_morph_atlas(models, rects)) return false;
  const MorphPacked packed = pack_morph_models(models, rects, core::default_workers());
  std::vector<GpuModel> table(models.size());
  morph.index_counts.clear();
  for (size_t m = 0; m < models.size(); ++m) {
    const MorphPacked::First& a = packed.first[m];
    table[m] = {a.vertex,
                models[m].vertex_count(),
                a.index,
                a.uv,
                {rects[m].x, rects[m].y, rects[m].w, rects[m].h},
                {models[m].skin.emissive_rgb[0], models[m].skin.emissive_rgb[1],
                 models[m].skin.emissive_rgb[2], models[m].skin.reflects}};
    morph.index_counts.push_back(static_cast<uint32_t>(models[m].indices.size()));
  }
  // A buffer past the device's largest storage binding cannot be bound: say so and draw none.
  const uint64_t cap = device.limits.maxStorageBufferBindingSize;
  const uint64_t vertex_bytes = packed.vertex_words * sizeof(uint32_t);
  const uint64_t index_bytes = packed.indices.size() * sizeof(uint32_t);
  if (vertex_bytes > cap || index_bytes > cap) {
    core::output::error(
        "render: the morph models' " + std::string(vertex_bytes > cap ? "vertices" : "triangles") +
        " take " + std::to_string(std::max(vertex_bytes, index_bytes)) +
        " bytes, past this GPU's largest storage binding of " + std::to_string(cap) +
        "; their models are not drawn. next: fewer frames or models in one "
        "create_morph, or a device with a larger maxStorageBufferBindingSize");
    return false;
  }
  std::vector<float> ramp4;
  for (size_t i = 0; i + 2 < ramps.rgb.size(); i += 3) {
    ramp4.insert(ramp4.end(), {ramps.rgb[i], ramps.rgb[i + 1], ramps.rgb[i + 2], 0});
  }
  if (ramp4.empty()) ramp4.assign(4 * size_t{kTintSteps}, 0.5f);

  auto upload = [&](const char* label, const void* data, size_t bytes) {
    wgpu::Buffer b = make_buffer(device, label, bytes < 16 ? 16 : bytes, BU::Storage);
    if (bytes > 0) device.queue.WriteBuffer(b, 0, data, bytes);
    return b;
  };
  morph.models = upload("morph.models", table.data(), table.size() * sizeof(GpuModel));
  morph.vertices = upload("morph.vertices", packed.vertices.get(), core::to_size(vertex_bytes));
  morph.uvs = upload("morph.uvs", packed.uvs.data(), packed.uvs.size() * sizeof(float));
  morph.indices = upload("morph.indices", packed.indices.data(), core::to_size(index_bytes));
  morph.ramps = upload("morph.ramps", ramp4.data(), ramp4.size() * sizeof(float));
  morph.draws = make_buffer(device, "morph.draws", kMaxMorphDraws * sizeof(GpuDraw), BU::Storage);
  morph.atlas = make_texture(device, "morph.atlas", kMorphAtlasSize, packed.atlas_h, 1,
                             wgpu::TextureFormat::RGBA8Unorm,
                             wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = morph.atlas;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kMorphAtlasSize * 4;
  layout.rowsPerImage = packed.atlas_h;
  wgpu::Extent3D size{kMorphAtlasSize, packed.atlas_h, 1};
  device.queue.WriteTexture(&dst, packed.atlas.get(), packed.atlas_bytes(), &layout, &size);
  // The slots: a layer each (one when none, so the binding has a texture).
  morph.slot_count = slot_count;
  wgpu::TextureDescriptor sd{};
  sd.label = "morph.slots";
  sd.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  sd.dimension = wgpu::TextureDimension::e2D;
  sd.size = {kMorphSlotSize, kMorphSlotSize, std::max(1u, slot_count)};
  sd.format = wgpu::TextureFormat::RGBA8Unorm;
  morph.slots = device.device.CreateTexture(&sd);
  wgpu::TextureViewDescriptor sv{};
  sv.dimension = wgpu::TextureViewDimension::e2DArray;
  morph.staged.assign(kMaxMorphDraws * sizeof(GpuDraw), 0);
  morph.staged_models.assign(kMaxMorphDraws, 0);
  morph.staged_figures.assign(kMaxMorphDraws, -1);
  morph.staged_material.assign(kMaxMorphDraws, kNoMaterial);
  morph.blended.reserve(kMaxMorphDraws);
  morph.bounds.assign(models.size() * 4, 0);
  core::parallel_bands(models.size(), kLoadBands, [&](size_t from, size_t to) {
    for (size_t m = from; m < to; ++m) bound_model(models[m], &morph.bounds[m * 4]);
  });
  morph.self_dealt.reserve(kMaxMorphDraws);
  morph.self_tiles.reserve(kMaxSelfShadows);
  morph.self_atlas =
      make_texture(device, "morph.self", kSelfShadowTile * kSelfShadowAcross,
                   kSelfShadowTile * kSelfShadowAcross, 1, wgpu::TextureFormat::Depth32Float,
                   wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  morph.self_view = morph.self_atlas.CreateView();

  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  morph.layout = make_layout(
      device, "morph",
      {Slot::storage_read, Slot::storage_verts, Slot::storage_verts, Slot::storage_verts,
       Slot::storage_read, Slot::storage_read, Slot::texture, Slot::texture_array, Slot::depth},
      vf);
  morph.group =
      make_group(device, "morph", morph.layout,
                 {morph.models, morph.vertices, morph.uvs, morph.indices, morph.draws, morph.ramps,
                  morph.atlas.CreateView(), morph.slots.CreateView(&sv), morph.self_view});
  // The self-shadow pass binds the buffers alone: the atlas is its target.
  morph.self_layout = make_layout(device, "morph.self",
                                  {Slot::storage_read, Slot::storage_read, Slot::storage_read,
                                   Slot::storage_read, Slot::storage_read},
                                  wgpu::ShaderStage::Vertex);
  morph.self_group =
      make_group(device, "morph.self", morph.self_layout,
                 {morph.models, morph.vertices, morph.uvs, morph.indices, morph.draws});
  upload_materials(device, morph, models);
  // Models read again in the same set (a recording, a server adding one) keep the pipelines the
  // first read made: a group layout made from the same descriptor is compatible with them, so
  // only the buffers, the atlas and the group are new, and no shader is compiled mid-level.
  if (morph.material_layout) {
    morph.p_material = pipelines.find("morph.material.draw");
    morph.p_material_blend = pipelines.find("morph.material.blend");
    if (morph.p_material == gpu::PipelineSet::kNone ||
        morph.p_material_blend == gpu::PipelineSet::kNone) {
      const std::string_view features[] = {"material"};
      add_morph_draws(device, pipelines, "morph.material",
                      gpu::create_shader(device, wgsl::morph, {features, kDrawn}, "morph"),
                      make_pipeline_layout(device, "morph.material",
                                           {frame, morph.layout, morph.material_layout}),
                      &morph.p_material, &morph.p_material_blend);
    }
  }
  if (const uint32_t first = pipelines.find("morph.draw"), second = pipelines.find("morph.blend"),
      third = pipelines.find("morph.self");
      first != gpu::PipelineSet::kNone && second != gpu::PipelineSet::kNone &&
      third != gpu::PipelineSet::kNone) {
    morph.p_draw = first;
    morph.p_blend = second;
    morph.p_self = third;
    return true;
  }
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::morph, gpu::ShaderCut{{}, kPlain}, "morph");
  add_morph_draws(device, pipelines, "morph", module,
                  make_pipeline_layout(device, "morph.draw", {frame, morph.layout}), &morph.p_draw,
                  &morph.p_blend);
  // Its own shadow: depth alone, from the light, the faces turned toward the light left out so
  // the tile holds the far side of every part (a lit face never meets its own depth).
  wgpu::DepthStencilState self_depth{};
  self_depth.format = wgpu::TextureFormat::Depth32Float;
  self_depth.depthWriteEnabled = true;
  self_depth.depthCompare = wgpu::CompareFunction::Less;
  wgpu::RenderPipelineDescriptor self{};
  self.label = "morph.self";
  self.layout = make_pipeline_layout(device, "morph.self", {frame, morph.self_layout});
  self.vertex.module = module;
  self.vertex.entryPoint = "vs_self";
  self.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  self.primitive.frontFace = wgpu::FrontFace::CW;
  self.primitive.cullMode = kSelfCull;
  self.depthStencil = &self_depth;
  morph.p_self = pipelines.add_render(device, self);
  return true;
}

void set_morph_probe(gpu::Device& device, Morph& morph, const wgpu::TextureView* cube) {
  for (size_t m = 0; m < morph.materials.size(); ++m) {
    if (!morph.material_views[m]) continue;
    morph.materials[m] = make_group(
        device, "morph.material", morph.material_layout,
        {morph.material_views[m], morph.material_sampler, cube ? *cube : morph.no_room_view});
  }
}

std::vector<uint8_t> slot_texels(const MorphSkin& skin) {
  std::vector<uint8_t> out(size_t{kMorphSlotSize} * kMorphSlotSize * 4, 0);
  if (skin.width == 0 || skin.height == 0 ||
      skin.rgba.size() < size_t{skin.width} * skin.height * 4)
    return out;
  for (uint32_t y = 0; y < kMorphSlotSize; ++y) {
    const uint32_t sy = static_cast<uint32_t>(uint64_t{y} * skin.height / kMorphSlotSize);
    for (uint32_t x = 0; x < kMorphSlotSize; ++x) {
      const uint32_t sx = static_cast<uint32_t>(uint64_t{x} * skin.width / kMorphSlotSize);
      const size_t src = size_t{sy} * skin.width + sx;
      uint8_t* t = &out[(size_t{y} * kMorphSlotSize + x) * 4];
      std::memcpy(t, &skin.rgba[src * 4], 3);
      t[3] = skin.marks.empty() ? kMarkPlain : skin.marks[src];
    }
  }
  return out;
}

bool set_morph_slot(gpu::Device& device, Morph& morph, uint32_t slot, const MorphSkin& skin) {
  if (slot >= morph.slot_count || skin.width == 0 || skin.height == 0) return false;
  const std::vector<uint8_t> texels = slot_texels(skin);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = morph.slots;
  dst.origin = {0, 0, slot};
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kMorphSlotSize * 4;
  layout.rowsPerImage = kMorphSlotSize;
  wgpu::Extent3D size{kMorphSlotSize, kMorphSlotSize, 1};
  device.queue.WriteTexture(&dst, texels.data(), texels.size(), &layout, &size);
  return true;
}

void deal_self_shadows(std::span<const MorphDraw> draws, const double eye[3], MorphSeeThrough mode,
                       std::vector<int32_t>& tiles) {
  tiles.assign(draws.size(), -1);
  // The nearest kMaxSelfShadows, kept sorted by insertion: no allocation, a few hundred draws.
  std::array<uint64_t, kMaxSelfShadows> best{};
  uint32_t kept = 0;
  for (uint32_t i = 0; i < draws.size(); ++i) {
    const MorphDraw& d = draws[i];
    if (d.self_shadow <= 0 || d.flat || d.shell_push > 0) continue;
    if (d.shade[0] <= 0 && d.shade[1] <= 0 && d.shade[2] <= 0) continue;
    const float dir2 = d.shade_dir[0] * d.shade_dir[0] + d.shade_dir[1] * d.shade_dir[1] +
                       d.shade_dir[2] * d.shade_dir[2];
    if (dir2 < 0.25f) continue;  // no way for the light to come from
    const float a = morph_blend_alpha(mode, d.alpha);
    if (mode == MorphSeeThrough::dither ? d.alpha <= 0 : a < 1) continue;  // not drawn solid
    double dist2 = 0;
    for (int k = 0; k < 3; ++k)
      dist2 += (d.now.position[k] - eye[k]) * (d.now.position[k] - eye[k]);
    const float f = static_cast<float>(dist2);
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof bits);  // a positive float's bits sort as the float
    const uint64_t key = uint64_t{bits} << 32 | i;
    if (kept == kMaxSelfShadows && key >= best[kept - 1]) continue;
    uint32_t at = kept < kMaxSelfShadows ? kept++ : kept - 1;
    while (at > 0 && best[at - 1] > key) {
      best[at] = best[at - 1];
      --at;
    }
    best[at] = key;
  }
  for (uint32_t r = 0; r < kept; ++r)
    tiles[static_cast<uint32_t>(best[r])] = static_cast<int32_t>(r);
}

float morph_blend_alpha(MorphSeeThrough mode, float alpha) {
  if (alpha >= 1) return 1;
  if (!(alpha > 0)) return 0;
  switch (mode) {
    case MorphSeeThrough::dither:
      return 1;
    case MorphSeeThrough::blend:
      return alpha;
    case MorphSeeThrough::thirds:
      return alpha > 2.0f / 3.0f ? 1.0f : alpha > 1.0f / 3.0f ? 2.0f / 3.0f : 1.0f / 3.0f;
  }
  return 1;
}

namespace {

// One draw packed into the next staged slot. `see_through`: over 0 the share the dither leaves
// out, under 0 the alpha it is blended at (negated), 0 solid (morph.wgsl's `shade_dir.w`).
void stage_draw(Morph& morph, const MorphDraw& d, const FrameView& view, float see_through,
                int32_t tile) {
  GpuDraw g{};
  auto place = [&](const MorphPose& p, float out[4], float rot[4]) {
    for (int k = 0; k < 3; ++k) out[k] = static_cast<float>(p.position[k] - view.eye[k]);
    out[3] = p.scale;
    std::memcpy(rot, p.rotation, sizeof p.rotation);
  };
  place(d.now, g.now_place, g.now_rotation);
  place(d.last, g.last_place, g.last_rotation);
  g.frames[0] = d.now.frame_a;
  g.frames[1] = d.now.frame_b;
  g.frames[2] = d.last.frame_a;
  g.frames[3] = d.last.frame_b;
  g.blends[0] = d.now.blend;
  g.blends[1] = d.last.blend;
  g.blends[2] = d.glow;
  g.blends[3] = d.outdoor;
  g.info[0] = d.model;
  g.info[1] = d.tint[0];
  g.info[2] = d.tint[1];
  g.info[3] = d.smooth ? 1 : 0;
  g.ambient[3] = d.light_in_white ? 1.0f : 0.0f;
  for (int k = 0; k < 3; ++k) {
    g.ambient[k] = d.ambient[k];
    g.shade[k] = d.shade[k];
    g.shade_dir[k] = d.shade_dir[k];
  }
  g.shade[3] = d.shade_back;
  g.shade_dir[3] = see_through;
  pack_warp(d.warp, g.warp);
  g.burn[0] = d.burn.charred;
  g.burn[1] = d.burn.embers;
  g.burn[2] = d.burn.etched;
  g.burn[3] = d.burn.seed;
  for (uint32_t w = 0; w < kMorphWounds; ++w) {
    const MorphWound& o = d.blood.wounds[w];
    float* b = &g.blood[size_t{w} * 8];
    b[0] = o.at[0], b[1] = o.at[1], b[2] = o.at[2], b[3] = o.size;
    b[4] = o.run, b[5] = o.wet, b[6] = o.seed;
  }
  g.skin[0] = d.skin < morph.index_counts.size() ? d.skin : d.model;
  g.skin[1] = d.slot < morph.slot_count ? d.slot + 1 : 0;
  if (d.shell_push > 0 || d.flat) {  // a shell: its colour in bytes (bit 24 set), its push's bits
    uint32_t rgb = 1u << 24;
    for (int k = 0; k < 3; ++k) {
      const float c = d.shell[k] < 0 ? 0 : d.shell[k] > 1 ? 1 : d.shell[k];
      rgb |= static_cast<uint32_t>(std::lround(c * 255.0f)) << (8 * k);
    }
    g.skin[2] = rgb;
    const float push = d.shell_push > 0 ? d.shell_push : 0.0f;
    std::memcpy(&g.skin[3], &push, sizeof(float));
  }
  if (d.flat) {  // a shadow: squashed onto the floor, which is relative to this frame's eye
    g.flat[0] = static_cast<float>(double(d.flat_y) - view.eye[1]);
    g.flat[1] = d.flat_lean[0];
    g.flat[2] = d.flat_lean[1];
    g.flat[3] = 1;
  }
  if (d.cut) {  // a level cut, relative to this frame's eye
    g.cut[0] = static_cast<float>(double(d.cut_y) - view.eye[1]);
    g.cut[3] = 1;
  }
  g.self_tile[0] = -1;
  g.self_tile[2] = static_cast<float>(d.figure + 1);
  if (tile >= 0) {  // its own shadow: the sphere round it, from the eye, and its tile
    const float* b = &morph.bounds[size_t{d.model} * 4];
    const float* q = d.now.rotation;
    const core::Vec3 o =
        core::rotate(core::Quat{q[0], q[1], q[2], q[3]},
                     core::Vec3{b[0] * d.now.scale, b[1] * d.now.scale, b[2] * d.now.scale});
    g.self_box[0] = g.now_place[0] + static_cast<float>(o.x);
    g.self_box[1] = g.now_place[1] + static_cast<float>(o.y);
    g.self_box[2] = g.now_place[2] + static_cast<float>(o.z);
    g.self_box[3] = b[3] * std::abs(d.now.scale);
    g.self_tile[0] = static_cast<float>(tile);
    g.self_tile[1] = d.self_shadow > 1 ? 1.0f : d.self_shadow;
    morph.self_tiles.push_back(static_cast<uint32_t>(tile) << 16 | morph.drawn);
  }
  std::memcpy(&morph.staged[morph.drawn * sizeof(GpuDraw)], &g, sizeof g);
  morph.staged_models[morph.drawn] = d.model;
  morph.staged_figures[morph.drawn] = d.figure;
  const bool made = d.material && g.skin[1] == 0 && g.skin[2] == 0 && morph.materials[g.skin[0]];
  morph.staged_material[morph.drawn] = made ? g.skin[0] : kNoMaterial;
  ++morph.drawn;
}

}  // namespace

void prepare_morph(gpu::Device& device, Morph& morph, std::span<const MorphDraw> draws,
                   const FrameView& view) {
  morph.drawn = 0;
  morph.solid = 0;
  morph.dropped = 0;
  morph.blended.clear();
  morph.self_tiles.clear();
  deal_self_shadows(draws, view.eye, morph.see_through, morph.self_dealt);
  const bool dither = morph.see_through == MorphSeeThrough::dither;
  for (uint32_t i = 0; i < draws.size(); ++i) {
    const MorphDraw& d = draws[i];
    if (d.model >= morph.index_counts.size()) continue;
    const float a = morph_blend_alpha(morph.see_through, d.alpha);
    if (!dither && a <= 0) continue;  // not drawn
    if (!dither && a < 1) {           // blended after the solid ones, farthest first
      double dist2 = 0;
      for (int k = 0; k < 3; ++k) {
        const double e = d.now.position[k] - view.eye[k];
        dist2 += e * e;
      }
      uint32_t bits = 0;
      const float f = static_cast<float>(dist2);
      std::memcpy(&bits, &f, sizeof bits);  // a positive float's bits sort as the float
      morph.blended.push_back(uint64_t{bits} << 32 | i);
      continue;
    }
    if (morph.drawn == kMaxMorphDraws) {
      ++morph.dropped;
      continue;
    }
    const float gone = dither && d.alpha < 1 ? 1.0f - (d.alpha > 0 ? d.alpha : 0.0f) : 0.0f;
    stage_draw(morph, d, view, gone, morph.self_dealt[i]);
  }
  morph.solid = morph.drawn;
  std::sort(morph.blended.begin(), morph.blended.end(), std::greater<>());
  for (const uint64_t key : morph.blended) {
    if (morph.drawn == kMaxMorphDraws) {
      ++morph.dropped;
      continue;
    }
    const MorphDraw& d = draws[static_cast<uint32_t>(key)];
    stage_draw(morph, d, view, -morph_blend_alpha(morph.see_through, d.alpha), -1);
  }
  if (morph.drawn > 0) {
    device.queue.WriteBuffer(morph.draws, 0, morph.staged.data(), morph.drawn * sizeof(GpuDraw));
  }
}

void encode_morph_shadows(const Morph& morph, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                          wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame) {
  if (morph.self_tiles.empty()) return;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = morph.self_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 1.0f;  // nothing between: every point lit
  wgpu::RenderPassDescriptor desc{};
  desc.label = "morph.shadows";
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "morph.shadows");
  PassStat& stat = rec.current();
  pass.SetPipeline(pipelines.render(morph.p_self));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, morph.self_group);
  for (const uint32_t t : morph.self_tiles) {
    const uint32_t tile = t >> 16, k = t & 0xffffu;
    const uint32_t row = tile / kSelfShadowAcross, col = tile % kSelfShadowAcross;
    const float x = static_cast<float>(col * kSelfShadowTile);
    const float y = static_cast<float>(row * kSelfShadowTile);
    const float side = static_cast<float>(kSelfShadowTile);
    pass.SetViewport(x, y, side, side, 0, 1);
    pass.Draw(morph.index_counts[morph.staged_models[k]], 1, 0, k);
    ++stat.draws;
  }
  pass.End();
}

void encode_morph(const Morph& morph, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                  const wgpu::BindGroup& frame) {
  // Nothing to draw opens no pass: a tiled GPU would load and store every target for it.
  if (morph.drawn == 0) return;
  encode_morph_shadows(morph, pipelines, rec, encoder, frame);
  wgpu::RenderPassEncoder pass = open_over_pass(rec, encoder, targets, "morph");
  draw_morph(morph, pipelines, rec, pass, frame);
  pass.End();
}

void draw_morph(const Morph& morph, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                wgpu::RenderPassEncoder& pass, const wgpu::BindGroup& frame) {
  if (morph.drawn == 0) return;
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, morph.group);
  uint32_t set = gpu::PipelineSet::kNone, worn = kNoMaterial;
  for (uint32_t k = 0; k < morph.drawn; ++k) {
    const uint32_t material = morph.staged_material[k];
    const bool made = material != kNoMaterial, solid = k < morph.solid;
    const uint32_t wanted = made ? (solid ? morph.p_material : morph.p_material_blend)
                                 : (solid ? morph.p_draw : morph.p_blend);
    if (wanted != set) pass.SetPipeline(pipelines.render(set = wanted));
    if (made && material != worn) pass.SetBindGroup(2, morph.materials[worn = material]);
    pass.Draw(morph.index_counts[morph.staged_models[k]], 1, 0, k);
    ++rec.current().draws;
  }
}

}  // namespace ge::render
