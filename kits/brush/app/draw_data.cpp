// The classic map experiment's data (classic_data.hpp): the pack, the atlases, the vertices, the
// liquid bodies and the lights.
//
// ge:summary The classic map experiment's data: the pack, atlases, liquid bodies and point lights
// ge:keywords lab classic bsp pack palette miptex atlas lightmap liquid-body point-light flicker
// ge:keywords surface-atlas relief seen-lights fill-light fixture
// ge:skill brush labs
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numeric>

#include "brush/anim.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/draw_data_internal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/app/palette_cells.hpp"
#include "brush/app/warp_grid.hpp"
#include "brush/bytes.hpp"
#include "brush/lights.hpp"
#include "brush/read.hpp"
#include "brush/srgb.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"
#include "prof/zones.hpp"

namespace ge::brush::app {

namespace {

using ge::brush::detail::Cursor;

bool fail(std::string* error, std::string what) {
  if (error) *error = std::move(what);
  return false;
}

// THE PADS' COLUMNS (Scene::column_vertices): kColumnSides sides of kColumnRadius units round
// each pad teleporter's middle, from the pad's top (kColumnFoot under the entity's origin, which
// stands over the pad) kColumnHeight up: a standing player's height and some.
constexpr int kColumnSides = 8;
constexpr float kColumnRadius = 20, kColumnFoot = 16, kColumnHeight = 64;

double number(const std::string& s, double fallback) {
  if (s.empty()) return fallback;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  return end == s.c_str() ? fallback : v;
}

bool vec3(const std::string& s, double out[3]) {
  return std::sscanf(s.c_str(), "%lf %lf %lf", &out[0], &out[1], &out[2]) == 3;
}

uint32_t hash32(uint32_t h) {
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  h ^= h >> 16;
  return h;
}

// A smooth value noise in 0..1 along t (a cubic between hashed knots a second apart).
double noise1(double t, uint32_t seed) {
  const double f = std::floor(t);
  const double u = t - f;
  const auto knot = [&](double k) {
    return double(hash32(uint32_t(int64_t(k)) * 0x9e3779b1u ^ seed) & 0xffffff) / 16777215.0;
  };
  const double s = u * u * (3 - 2 * u);
  return knot(f) + (knot(f + 1) - knot(f)) * s;
}

}  // namespace

bool read_pack(const std::string& path, Pack* out, std::string* error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return fail(error, "cannot open the pack " + path);
  out->bytes.assign(std::istreambuf_iterator<char>(in), {});
  Cursor c{out->bytes};
  const std::string magic = c.name(4);
  const uint32_t dir = c.u32(), len = c.u32();
  if (magic != "PACK" || c.bad || dir > out->bytes.size() || len > out->bytes.size() - dir ||
      len % 64 != 0) {
    return fail(error,
                path + " is not a pack file (no PACK header, or its directory lies outside it)");
  }
  Cursor d{out->bytes};
  d.at = dir;
  for (uint32_t i = 0; i < len / 64; ++i) {
    Pack::Entry e;
    e.name = d.name(56);
    e.offset = d.u32();
    e.size = d.u32();
    if (e.offset > out->bytes.size() || e.size > out->bytes.size() - e.offset) {
      return fail(error, path + ": the file " + e.name + " lies outside the pack");
    }
    out->files.push_back(std::move(e));
  }
  return true;
}

std::span<const uint8_t> pack_file(const Pack& pack, std::string_view name) {
  for (const Pack::Entry& e : pack.files) {
    if (e.name == name) return std::span<const uint8_t>(pack.bytes).subspan(e.offset, e.size);
  }
  return {};
}

bool set_colormap(Scene& scene, std::span<const uint8_t> rows, std::span<const uint8_t> palette) {
  scene.colormap = {};
  if (rows.size() < size_t(kColormapRows) * 256 || palette.size() < 768) return false;
  const size_t light = size_t(256) * kColormapRows, blend = size_t(256) * kBlendRows;
  const bool blended = rows.size() >= light + blend;
  const size_t count = light + 256 + (blended ? blend : 0);
  Texels level(count * 4, uint8_t{0});
  for (size_t i = 0; i < count; ++i) {
    const uint8_t idx = i < light         ? rows[i]
                        : i < light + 256 ? uint8_t(i & 255)
                                          : rows[i - 256];  // the table
    for (size_t c = 0; c < 3; ++c) level[i * 4 + c] = palette[size_t(idx) * 3 + c];
    level[i * 4 + 3] = 255;
  }
  if (blended) {  // what the mix asks of each pixel: which index a colour is
    const std::vector<uint8_t> cells = palette_cells(palette.first(768));
    level.insert(level.end(), cells.begin(), cells.end());
  }
  scene.colormap.width = 256;
  scene.colormap.height = uint32_t(level.size() / 1024);
  scene.colormap.levels.push_back(std::move(level));
  return true;
}

double style_level(std::string_view pattern, double t) {
  if (pattern.empty()) return 1;
  const auto at = size_t(std::floor(std::max(t, 0.0) * kStyleRate)) % pattern.size();
  return double(std::clamp(pattern[at], 'a', 'z') - 'a') / double('m' - 'a');
}

namespace {

// `pattern`'s level from letter `whole` toward the next by `f` (0..1).
double style_between(std::string_view pattern, double whole, double f) {
  const auto letter = [&](double k) {
    const auto i = size_t(k) % pattern.size();
    return double(std::clamp(pattern[i], 'a', 'z') - 'a') / double('m' - 'a');
  };
  return letter(whole) + (letter(whole + 1) - letter(whole)) * f;
}

}  // namespace

double style_level_lerped(std::string_view pattern, double t) {
  if (pattern.empty()) return 1;
  const double at = std::max(t, 0.0) * kStyleRate;
  const double whole = std::floor(at);
  return style_between(pattern, whole, at - whole);
}

double style_level_glided(std::string_view pattern, double t) {
  if (pattern.empty()) return 1;
  const double at = std::max(t, 0.0) * kStyleRate;
  const double whole = std::floor(at);
  const auto letter = [&](double k) {
    const auto i = size_t(k) % pattern.size();
    return double(std::clamp(pattern[i], 'a', 'z') - 'a') / double('m' - 'a');
  };
  const double f = at - whole;
  const double ease = f * f * (3 - 2 * f);
  return letter(whole) + (letter(whole + 1) - letter(whole)) * ease;
}

double heading_of(double angle_deg) {
  return 3.14159265358979 / 2 - angle_deg * 3.14159265358979 / 180;
}

double flicker_at(const PointLight& l, double t) {
  const double phase = double(l.seed % 1000) / 1000.0;
  switch (l.flicker) {
    case Flicker::steady:
      return 1;
    case Flicker::candle: {
      // A flame: a slow sway and a fast flutter under it, never out.
      const double sway = noise1(t * 3.1 + phase * 50, l.seed);
      const double flutter = noise1(t * 13.0 + phase * 90, l.seed ^ 0x5bd1e995u);
      return 0.72 + 0.2 * sway + 0.12 * flutter;
    }
    case Flicker::pulse:
      return 0.6 + 0.4 * std::sin(6.2831853 * (t / 2.4 + phase));
    case Flicker::strobe:
      return std::fmod(t * 2 + phase, 1.0) < 0.5 ? 1.0 : 0.12;
    case Flicker::buzz: {
      // A failing tube: on, with now and then a stutter.
      const double n = noise1(t * 7 + phase * 30, l.seed);
      return n > 0.82 ? 0.25 + 0.3 * noise1(t * 40, l.seed ^ 0x27d4eb2du) : 1.0;
    }
  }
  return 1;
}

namespace {

// A texel's light against white's, linear.
double light_of(const uint8_t* t) {
  return 0.2126 * srgb_decode(t[0]) + 0.7152 * srgb_decode(t[1]) + 0.0722 * srgb_decode(t[2]);
}

}  // namespace

namespace detail::draw_data {

// A sky texture's colours (RGBA, w x h): the left half its cloud layer, a texel with alpha 1 (the
// palette's first colour) see-through; the right half its back layer.
SkyColours sky_colours_of(const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h) {
  SkyColours c;
  double clouds = 0, backs = 0, blacks = 0;
  for (uint32_t y = 0; y < h; ++y)
    for (uint32_t x = 0; x < w; ++x) {
      const uint8_t* t = &rgba[(size_t(y) * w + x) * 4];
      const bool front = x < w / 2;
      if (front && t[3] == 1) continue;
      double* sum = front ? c.cloud : c.back;
      for (int k = 0; k < 3; ++k) sum[k] += srgb_decode(t[k]);
      (front ? clouds : backs) += 1;
      if (!front && light_of(t) < kSkyBlack) blacks += 1;
    }
  c.black = blacks / std::max(backs, 1.0);
  for (int k = 0; k < 3; ++k) {
    c.cloud[k] /= std::max(clouds, 1.0);
    c.back[k] /= std::max(backs, 1.0);
  }
  const uint32_t half = w / 2;  // the cloud layer's texels across
  c.cover = clouds / std::max(double(half) * h, 1.0);
  c.found = backs > 0;
  return c;
}

}  // namespace detail::draw_data

void free_uploaded(Scene& scene) {
  for (Atlas* a : {&scene.surface, &scene.cover, &scene.palette_indices, &scene.sky_box})
    for (Texels& level : a->levels) Texels().swap(level);
}

void free_finer_textures(Scene& scene) {
  Atlas& a = scene.textures;
  for (uint32_t k = 0; k < a.finer && k + 1 < a.levels.size(); ++k) Texels().swap(a.levels[k]);
}

SkyColours sky_box_colours(const Scene& scene) {
  SkyColours c;
  const uint32_t n = scene.sky_box_face;
  if (n == 0 || scene.sky_box.levels.empty()) return c;
  const Texels& texels = scene.sky_box.levels[0];
  const uint32_t w = scene.sky_box.width;
  double sum[3] = {0, 0, 0}, count = 0, blacks = 0;
  for (uint32_t f = 0; f < 6; ++f) {
    if (kSkyBoxLook[f][1] < 0) continue;  // the face below the horizon
    const bool side = kSkyBoxLook[f][1] == 0;
    const uint32_t ox = (f % 3) * n, oy = (f / 3) * n;
    for (uint32_t j = 0; j < (side ? n / 2 : n); ++j)  // a side's upper half
      for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* t = &texels[((size_t(oy) + j) * w + ox + i) * 4];
        for (int k = 0; k < 3; ++k) sum[k] += srgb_decode(t[k]);
        count += 1;
        if (light_of(t) < kSkyBlack) blacks += 1;
      }
  }
  if (count <= 0) return c;
  for (int k = 0; k < 3; ++k) c.cloud[k] = c.back[k] = sum[k] / count;
  c.black = blacks / count;
  c.cover = 0.5;
  c.found = true;
  c.box = true;
  return c;
}

namespace {

// THE FLAMES' FACES AS FIRES (Texture::fire, a 46 map's under r_flames): the faces of one flame
// (crossed quads, kFlameJoin units apart at most) are one fire, its base at their box's foot, a
// wall torch when shorter than kFlameLarge units, else a large flame; it burns in the light of the
// nearest light entity within kFlameLightReach units that has no fire yet, or of a light of its
// own that lights nothing when none is.
constexpr float kFlameJoin = 24, kFlameLarge = 48, kFlameLightReach = 96;

void flame_faces_fires(Scene& s) {
  const Map& m = s.map;
  struct Flame {
    float lo[3], hi[3];
  };
  std::vector<Flame> flames;
  for (const Surface& sf : m.surfaces) {
    if (sf.texture >= m.textures.size() || !m.textures[sf.texture].fire || sf.count == 0) continue;
    Flame f{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    for (uint32_t i = sf.first; i < sf.first + sf.count && i < m.indices.size(); ++i) {
      if (m.indices[i] >= m.vertices.size()) continue;
      const Vertex& v = m.vertices[m.indices[i]];
      for (int k = 0; k < 3; ++k) {
        f.lo[k] = std::min(f.lo[k], v.pos[k]);
        f.hi[k] = std::max(f.hi[k], v.pos[k]);
      }
    }
    if (f.lo[0] > f.hi[0]) continue;
    Flame* into = nullptr;
    for (Flame& g : flames) {
      bool near = true;
      for (int k = 0; k < 3 && near; ++k)
        near = f.lo[k] < g.hi[k] + kFlameJoin && f.hi[k] > g.lo[k] - kFlameJoin;
      if (near) {
        into = &g;
        break;
      }
    }
    if (into == nullptr) {
      flames.push_back(f);
      continue;
    }
    for (int k = 0; k < 3; ++k) {
      into->lo[k] = std::min(into->lo[k], f.lo[k]);
      into->hi[k] = std::max(into->hi[k], f.hi[k]);
    }
  }
  for (const Flame& f : flames) {
    const float foot[3] = {0.5f * (f.lo[0] + f.hi[0]), 0.5f * (f.lo[1] + f.hi[1]), f.lo[2]};
    double at[3];
    to_engine(foot, at);
    PointLight* by = nullptr;
    double nearest = kFlameLightReach * kUnitM;
    for (PointLight& l : s.lights) {
      if (l.fire != Fire::none) continue;
      const double d = std::hypot(l.pos[0] - at[0], l.pos[1] - at[1], l.pos[2] - at[2]);
      if (d < nearest) nearest = d, by = &l;
    }
    if (by == nullptr) {
      PointLight own;
      for (int k = 0; k < 3; ++k) own.pos[k] = at[k];
      own.value = 0;
      own.reach = 0;
      s.lights.push_back(own);
      by = &s.lights.back();
    }
    by->fire = f.hi[2] - f.lo[2] < kFlameLarge ? Fire::wall_torch : Fire::large;
    by->fire_placed = true;
    const float wide = std::max(f.hi[0] - f.lo[0], f.hi[1] - f.lo[1]), tall = f.hi[2] - f.lo[2];
    by->fire_box[0] = uint8_t(std::clamp(wide, 0.0f, 255.0f));
    by->fire_box[1] = uint8_t(std::clamp(tall, 0.0f, 255.0f));
    for (int k = 0; k < 3; ++k) by->fire_at[k] = at[k];
  }
}

void stand_columns(Scene& s) {
  for (const Entity& e : s.map.entities) {
    double o[3];
    if (e.get("classname") != "misc_teleporter" || !vec3(e.get("origin"), o)) continue;
    const uint32_t base = uint32_t(s.column_vertices.size());
    const float foot = float(o[2]) - kColumnFoot;
    for (int side = 0; side <= kColumnSides; ++side) {
      const double a = 2.0 * 3.14159265358979323846 * side / kColumnSides;
      const float c = float(std::cos(a)), n = float(std::sin(a));
      for (int top = 0; top < 2; ++top) {
        const float p[3] = {float(o[0]) + kColumnRadius * c, float(o[1]) + kColumnRadius * n,
                            foot + (top ? kColumnHeight : 0.0f)};
        double at[3];
        to_engine(p, at);
        DrawVertex v{};
        for (int k = 0; k < 3; ++k) v.pos[k] = float(at[k]);
        const float out_of[3] = {c, n, 0};
        double nrm[3];
        to_engine(out_of, nrm);
        const double len = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
        for (int k = 0; k < 3; ++k) v.nrm[k] = float(nrm[k] / len);
        v.st[0] = float(side) / kColumnSides;
        v.st[1] = float(top);
        v.kind = kTele;
        s.column_vertices.push_back(v);
      }
    }
    for (uint32_t side = 0; side < uint32_t(kColumnSides); ++side) {
      const uint32_t a = base + 2 * side, b = a + 2;
      for (const uint32_t i : {a, b, b + 1, a, b + 1, a + 1}) s.column_indices.push_back(i);
    }
    const float mid[3] = {float(o[0]), float(o[1]), foot + 0.5f * kColumnHeight};
    Portal panel;
    to_engine(mid, panel.centre);
    panel.normal[0] = 1;
    panel.normal[1] = panel.normal[2] = 0;
    panel.width = 2 * kColumnRadius * kUnitM;
    panel.height = kColumnHeight * kUnitM;
    panel.area = panel.width * panel.height;
    panel.round = true;
    s.column_portals.push_back(panel);
  }
}

}  // namespace

bool load_scene(const Pack& pack, std::string_view path, std::span<const uint8_t> palette,
                Scene* out, std::string* error, const TextureSource& source,
                std::span<const uint8_t> lit, std::string* lit_refused, const ReadOptions& read) {
  Scene& s = *out;
  s.name = std::string(path);
  const std::span<const uint8_t> file = pack_file(pack, path);
  if (file.empty()) return fail(error, "the pack has no " + std::string(path));
  if (palette.size() < 768) return fail(error, "the palette is not 768 bytes");
  ge::prof::ZoneParts part;
  part.begin(ge::prof::zone_id("load.read.scene.bsp"));
  if (!read_bsp(file, &s.map, error, read)) return false;
  if (!lit.empty()) {
    std::string why;
    if (!read_lit(lit, &s.map, &why) && lit_refused != nullptr) *lit_refused = why;
  }
  const Map& m = s.map;

  detail::draw_data::Loading L(s, source);
  part.begin(ge::prof::zone_id("load.read.scene.textures"));
  detail::draw_data::place_textures(L, file, palette);
  part.begin(ge::prof::zone_id("load.read.scene.lightmaps"));
  detail::draw_data::place_lightmaps(L);
  part.begin(ge::prof::zone_id("load.read.scene.lay"));
  detail::draw_data::lay_frames(L);
  detail::draw_data::lay_vertices(L);
  detail::draw_data::group_pools(L);
  detail::draw_data::merge_panels(L);
  stand_columns(s);

  part.begin(ge::prof::zone_id("load.read.scene.lights"));
  // ── The start, and the lights (brush/lights.hpp reads them) ──
  for (const Entity& e : m.entities) {
    double o[3];
    if (e.get("classname") == "info_player_start" && vec3(e.get("origin"), o)) {
      float f[3] = {float(o[0]), float(o[1]), float(o[2] + 22)};
      to_engine(f, s.start);
      s.start_heading = heading_of(number(e.get("angle"), 0));
    }
  }
  uint32_t n = 0;
  for (const LightEntity& le : light_entities(m)) {
    PointLight l;
    for (int k = 0; k < 3; ++k) l.pos[k] = le.pos[k];
    l.value = le.value;
    l.reach = le.reach;
    l.gain = le.gain;
    l.soft_m = le.soft_m;
    l.spot = le.spot;
    for (int k = 0; k < 3; ++k) l.dir[k] = le.dir[k];
    l.cone_cos[0] = le.cone_cos[0];
    l.cone_cos[1] = le.cone_cos[1];
    l.seed = hash32(++n * 0x9e3779b1u);
    l.flame = le.flame;
    if (l.flame) l.fire = le.torch ? Fire::wall_torch : le.large ? Fire::large : Fire::flame;
    switch (le.style) {
      case 2:
      case 5:
      case 11:
        l.flicker = Flicker::pulse;
        break;
      case 4:
      case 9:
        l.flicker = Flicker::strobe;
        break;
      case 10:
        l.flicker = Flicker::buzz;
        break;
      case 1:
      case 3:
      case 6:
      case 7:
      case 8:
        l.flicker = Flicker::candle;
        break;
      default:
        l.flicker = l.flame ? Flicker::candle : Flicker::steady;
    }
    for (int k = 0; k < 3; ++k) l.colour[k] = le.colour[k];
    l.globe = le.globe;
    s.lights.push_back(l);
  }
  // The lamp panels as lights (38: its rooms lit from their faces more than from its entities),
  // each in its texture's colour as its face glows, saturated as a lamp's is (rebake.hpp's).
  const std::vector<PanelLight> panels = panel_lights(m);
  if (!panels.empty()) {
    const std::vector<std::array<float, 3>> means = texture_means(s);
    for (const PanelLight& p : panels) {
      PointLight l;
      for (int k = 0; k < 3; ++k) l.pos[k] = p.light.pos[k];
      l.value = p.light.value;
      l.reach = p.light.reach;
      l.seed = hash32(++n * 0x9e3779b1u);
      double c[3] = {1, 1, 1};
      if (p.texture < means.size()) {
        const auto& t = means[p.texture];
        const double top = std::max({double(t[0]), double(t[1]), double(t[2])});
        if (top > 0)
          for (int k = 0; k < 3; ++k) c[k] = (t[size_t(k)] / top) * (t[size_t(k)] / top);
      }
      const double luma = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
      for (int k = 0; k < 3; ++k) l.colour[k] = luma > 0 ? c[k] / luma : p.light.colour[k];
      l.panel = true;
      s.lights.push_back(l);
    }
  }
  flame_faces_fires(s);
  place_fires(s);
  seen_lights(s);
  s.holes = texture_holes(s);
  return true;
}

// Each texture's rectangle in the atlas (DrawVertex::rect), from a vertex of the first face that
// wears it; null: no drawn face does.
static std::vector<const float*> texture_rects(const Scene& scene) {
  std::vector<const float*> out(scene.map.textures.size(), nullptr);
  std::vector<int64_t> drawn(scene.map.vertices.size(), -1);
  for (size_t i = 0; i < scene.vertices.size(); ++i)
    if (scene.vertices[i].source < drawn.size()) drawn[scene.vertices[i].source] = int64_t(i);
  for (const Surface& sf : scene.map.surfaces) {
    if (sf.count == 0 || sf.texture >= out.size() || out[sf.texture] != nullptr) continue;
    const int64_t di = drawn[scene.map.indices[sf.first]];
    if (di >= 0) out[sf.texture] = scene.vertices[size_t(di)].rect;
  }
  return out;
}

std::vector<std::array<float, 3>> texture_means(const Scene& scene) {
  std::vector<std::array<float, 3>> out(scene.map.textures.size(), {0.5f, 0.5f, 0.5f});
  const Atlas& a = scene.textures;
  if (a.levels.empty()) return out;
  const std::vector<const float*> rects = texture_rects(scene);
  for (size_t tex = 0; tex < out.size(); ++tex) {
    if (rects[tex] == nullptr) continue;
    const float* r = rects[tex];
    const auto x0 = uint32_t(r[0]), y0 = uint32_t(r[1]), w = uint32_t(r[2]), h = uint32_t(r[3]);
    double sum[3] = {0, 0, 0}, n = 0;
    for (uint32_t y = y0; y < std::min(y0 + h, a.height); ++y)
      for (uint32_t x = x0; x < std::min(x0 + w, a.width); ++x) {
        const uint8_t* t = a.texel(x, y);
        for (int k = 0; k < 3; ++k) sum[k] += srgb_decode(t[k]);
        n += 1;
      }
    if (n > 0) {
      for (int k = 0; k < 3; ++k) out[tex][size_t(k)] = float(sum[k] / n);
    }
  }
  return out;
}

std::vector<TextureHoles> texture_holes(const Scene& scene) {
  constexpr uint8_t kSolidFrom = 128;  // the cover the drawn face is cut at (Scene::cover)
  const Atlas& a = scene.cover;
  std::vector<TextureHoles> out(scene.map.textures.size());
  if (a.levels.empty()) return out;
  const std::vector<const float*> rects = texture_rects(scene);
  for (size_t t = 0; t < out.size() && t < scene.st_texels.size(); ++t) {
    if (rects[t] == nullptr) continue;
    const float* r = rects[t];
    const auto x0 = uint32_t(r[0]), y0 = uint32_t(r[1]), w = uint32_t(r[2]), h = uint32_t(r[3]);
    if (w == 0 || h == 0) continue;
    size_t k = 0;
    while (k + 1 < a.levels.size() && std::max(w, h) >> k > kHolesMost) ++k;
    bake::Holes cut;
    cut.width = std::max(w >> k, 1u);
    cut.height = std::max(h >> k, 1u);
    size_t open = 0;
    for (uint32_t y = 0; y < cut.height; ++y)
      for (uint32_t x = 0; x < cut.width; ++x) {
        const size_t at = size_t((y0 >> k) + y) * (a.width >> k) + (x0 >> k) + x;
        const bool stops = at >= a.levels[k].size() || a.levels[k][at] >= kSolidFrom;
        cut.stops.push_back(stops ? 1 : 0);
        open += stops ? 0 : 1;
      }
    if (open == 0) continue;
    cut.open = float(double(open) / double(cut.stops.size()));
    out[t].picture = std::move(cut);
    out[t].per_st[0] = scene.st_texels[t][0] / float(w);
    out[t].per_st[1] = scene.st_texels[t][1] / float(h);
  }
  return out;
}

size_t seen_lights(Scene& scene) {
  const Atlas& a = scene.textures;
  // Each drawn face's box (engine m) and whether its texture glows, its share read off the atlas
  // once a texture (a face's rectangle from its first vertex).
  std::vector<int8_t> glows(scene.map.textures.size(), -1);
  struct Box {
    double lo[3], hi[3];
  };
  std::vector<Box> lamps;
  for (size_t si = 0; si < scene.face_runs.size() && si < scene.map.surfaces.size(); ++si) {
    const uint32_t first = scene.face_runs[si][0], count = scene.face_runs[si][1];
    if (count < 3 || a.levels.empty()) continue;
    const DrawVertex& v0 = scene.vertices[scene.indices[first]];
    if (v0.kind == uint32_t(kSky) || v0.kind == uint32_t(kHidden)) continue;
    const uint32_t tex = scene.map.surfaces[si].texture;
    if (tex >= glows.size()) continue;
    if (glows[tex] < 0) {
      const auto x0 = uint32_t(v0.rect[0]), y0 = uint32_t(v0.rect[1]);
      const uint32_t x1 = std::min(x0 + uint32_t(v0.rect[2]), a.width),
                     y1 = std::min(y0 + uint32_t(v0.rect[3]), a.height);
      double lit = 0, n = 0;
      for (uint32_t y = y0; y < y1; ++y)
        for (uint32_t x = x0; x < x1; ++x) {
          lit += a.levels[0][(size_t(y) * a.width + x) * 4 + 3] == 255 ? 1 : 0;
          n += 1;
        }
      glows[tex] = n > 0 && lit >= kFixtureGlow * n ? 1 : 0;
    }
    if (glows[tex] == 0) continue;
    Box b{{1e30, 1e30, 1e30}, {-1e30, -1e30, -1e30}};
    for (uint32_t i = first; i < first + count; ++i) {
      const float* p = scene.vertices[scene.indices[i]].pos;
      for (int k = 0; k < 3; ++k) {
        b.lo[k] = std::min(b.lo[k], double(p[k]));
        b.hi[k] = std::max(b.hi[k], double(p[k]));
      }
    }
    lamps.push_back(b);
  }
  size_t seen = 0;
  for (PointLight& l : scene.lights) {
    l.seen = l.flame || l.fire != Fire::none || l.globe || l.panel;
    for (size_t i = 0; i < lamps.size() && !l.seen; ++i) {
      double d2 = 0;
      for (int k = 0; k < 3; ++k) {
        const double out = std::max({lamps[i].lo[k] - l.pos[k], l.pos[k] - lamps[i].hi[k], 0.0});
        d2 += out * out;
      }
      l.seen = d2 <= kFixtureM * kFixtureM;
    }
    seen += l.seen ? 1 : 0;
  }
  return seen;
}

std::vector<bake::Light> bake_lights(const Scene& scene, double strength) {
  std::vector<bake::Light> out;
  for (const PointLight& l : scene.lights) {
    if (l.physical || l.panel) continue;
    LightEntity le;
    for (int k = 0; k < 3; ++k) le.pos[k] = l.pos[k];
    le.value = l.value;
    le.reach = l.reach;
    for (int k = 0; k < 3; ++k) le.colour[k] = l.colour[k];
    out.push_back(bake_light_of(le, strength));
  }
  return out;
}

void attach_rebake(Scene& scene, Rebaked baked) {
  scene.rebaked = std::move(baked);
  const std::vector<float>& lm = scene.rebaked.lm;
  for (DrawVertex& v : scene.vertices) {
    const bool has = size_t(v.source) * 2 + 1 < lm.size();
    v.lm2[0] = has ? lm[size_t(v.source) * 2] : -1;
    v.lm2[1] = has ? lm[size_t(v.source) * 2 + 1] : -1;
  }
}

}  // namespace ge::brush::app
