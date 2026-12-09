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
#include "brush/app/material_scene.hpp"
#include "brush/app/warp_grid.hpp"
#include "brush/bytes.hpp"
#include "brush/lights.hpp"
#include "brush/read.hpp"
#include "brush/srgb.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"

namespace ge::brush::app {

namespace {

using detail::Cursor;

// Mip `out` (tw x th RGBA) of the pw x ph level above it: each texel the mean of its four.
void halve(const std::vector<uint8_t>& above, uint32_t pw, uint32_t ph, std::vector<uint8_t>& out,
           uint32_t tw, uint32_t th) {
  out.assign(size_t(tw) * th * 4, 0);
  for (uint32_t y = 0; y < th; ++y)
    for (uint32_t x = 0; x < tw; ++x)
      for (int c = 0; c < 4; ++c) {
        int sum = 0;
        for (uint32_t d = 0; d < 4; ++d) {
          const uint32_t sx = std::min(2 * x + d % 2, pw - 1);
          const uint32_t sy = std::min(2 * y + d / 2, ph - 1);
          sum += above[(size_t(sy) * pw + sx) * 4 + size_t(c)];
        }
        out[(size_t(y) * tw + x) * 4 + size_t(c)] = uint8_t(sum / 4);
      }
}

// A lamp's texture (`Texture::lamp`, under `TextureSource::lamps`): its bright texels glow (alpha
// 255) on every level, the texels at kLampShare of the brightest level-0 texel's luma or more and
// never under kLampFloor, so a fixture's panel glows and its frame stays lit by the room.
constexpr int kLampShare = 70, kLampFloor = 96;
int luma(const uint8_t* t) { return (77 * t[0] + 150 * t[1] + 29 * t[2]) >> 8; }
void mark_lamp(std::vector<std::vector<uint8_t>>& levels) {
  if (levels.empty()) return;
  int top = 0;
  for (size_t j = 0; j + 3 < levels[0].size(); j += 4) top = std::max(top, luma(&levels[0][j]));
  const int at = std::max(top * kLampShare / 100, kLampFloor);
  if (top < kLampFloor) return;
  for (std::vector<uint8_t>& level : levels)
    for (size_t j = 0; j + 3 < level.size(); j += 4)
      if (luma(&level[j]) >= at) level[j + 3] = 255;
}

bool fail(std::string* error, std::string what) {
  if (error) *error = std::move(what);
  return false;
}

// A shelf packer: rectangles placed left to right in rows of the tallest so far.
struct Shelf {
  uint32_t width;
  uint32_t x = 0, y = 0, row = 0;
  explicit Shelf(uint32_t w) : width(w) {}
  void place(uint32_t w, uint32_t h, uint32_t* ox, uint32_t* oy) {
    if (x + w > width) {
      x = 0;
      y += row;
      row = 0;
    }
    *ox = x;
    *oy = y;
    x += w;
    row = std::max(row, h);
  }
  uint32_t height() const { return y + row; }
};

uint32_t up_to(uint32_t v, uint32_t m) { return (v + m - 1) / m * m; }

using Mips = MapPicture;

// How a liquid is drawn, by the mark its map's reader set.
Kind kind_of(Liquid l) {
  switch (l) {
    case Liquid::water:
      return kWater;
    case Liquid::slime:
      return kSlime;
    case Liquid::lava:
      return kLava;
    case Liquid::teleport:
      return kTele;
    case Liquid::none:
    case Liquid::other:
      break;
  }
  return kWarp;  // another warped surface: drawn as it is
}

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
  scene.colormap.width = 256;
  scene.colormap.height = uint32_t(count / 256);
  std::vector<uint8_t> level(count * 4);
  for (size_t i = 0; i < count; ++i) {
    const uint8_t idx = i < light         ? rows[i]
                        : i < light + 256 ? uint8_t(i & 255)
                                          : rows[i - 256];  // the table
    for (size_t c = 0; c < 3; ++c) level[i * 4 + c] = palette[size_t(idx) * 3 + c];
    level[i * 4 + 3] = 255;
  }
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

}  // namespace

SkyColours sky_box_colours(const Scene& scene) {
  SkyColours c;
  const uint32_t n = scene.sky_box_face;
  if (n == 0 || scene.sky_box.levels.empty()) return c;
  const std::vector<uint8_t>& texels = scene.sky_box.levels[0];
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
  return c;
}

bool load_scene(const Pack& pack, std::string_view path, std::span<const uint8_t> palette,
                Scene* out, std::string* error, const TextureSource& source,
                std::span<const uint8_t> lit, std::string* lit_refused) {
  Scene& s = *out;
  s.name = std::string(path);
  const std::span<const uint8_t> file = pack_file(pack, path);
  if (file.empty()) return fail(error, "the pack has no " + std::string(path));
  if (palette.size() < 768) return fail(error, "the palette is not 768 bytes");
  if (!read_bsp(file, &s.map, error)) return false;
  if (!lit.empty()) {
    std::string why;
    if (!read_lit(lit, &s.map, &why) && lit_refused != nullptr) *lit_refused = why;
  }
  const Map& m = s.map;

  // ── The texture atlas: every texture at its rectangle, rounded so each mip halves it ──
  // A source may hand a texture larger than the map's (2, 4 or 8 times across: an upscaled copy);
  // its rectangle is that much larger and its faces' texture coordinates scaled to match. The
  // frames of an animated sequence keep one scale, or all fall back to the map's own.
  // The pictures: the game's own reader's (`TextureSource::pictures`), else what the file carries
  // (only 29 and BSP2 do; another family's come from the source or are checks).
  std::vector<Mips> read;
  if (source.pictures == nullptr && (m.family == Family::v29 || m.family == Family::bsp2))
    read = read_map_pictures(file);
  const std::vector<Mips>& mips = source.pictures != nullptr ? *source.pictures : read;
  const TextureAnims anims = build_texture_anims(m);
  struct Placed {
    uint32_t x = 0, y = 0, w = 16, h = 16;
  };
  // The pictures the faces' reflections are laid from (MapPicture::reflection), each once, placed
  // in the atlas after the map's textures.
  const size_t n_tex = m.textures.size();
  std::vector<const MapPicture*> reflections;
  std::vector<uint32_t> reflection_of(n_tex, UINT32_MAX);
  for (size_t i = 0; i < n_tex && i < mips.size(); ++i) {
    const MapPicture& p = mips[i];
    if (p.reflection.empty() || p.shine.size() != size_t(p.rgba_width) * p.rgba_height ||
        p.reflection.size() != size_t(p.reflection_width) * p.reflection_height * 4)
      continue;
    const auto same =
        std::find_if(reflections.begin(), reflections.end(),
                     [&](const MapPicture* r) { return r->reflection_name == p.reflection_name; });
    reflection_of[i] = uint32_t(same - reflections.begin());
    if (same == reflections.end()) reflections.push_back(&p);
  }
  const size_t entries = n_tex + reflections.size();
  std::vector<Placed> placed(entries);
  std::vector<uint32_t> scale_of(entries, 1);
  std::vector<std::vector<uint8_t>> own(entries);
  std::vector<std::vector<uint8_t>> own_surface(entries);  // TextureSource::surface's
  for (size_t i = 0; i < m.textures.size(); ++i) {
    if (s.sky_texture == UINT32_MAX && m.textures[i].sky) s.sky_texture = uint32_t(i);
  }
  const auto size_of = [&](size_t i) {
    if (i >= n_tex) {
      const MapPicture& r = *reflections[i - n_tex];
      return std::pair<uint32_t, uint32_t>{r.reflection_width, r.reflection_height};
    }
    if (i < mips.size() && mips[i].width > 0)
      return std::pair<uint32_t, uint32_t>{mips[i].width, mips[i].height};
    if (i < mips.size() && !mips[i].rgba.empty())  // a full-colour picture with no indexed one
      return std::pair<uint32_t, uint32_t>{mips[i].rgba_width, mips[i].rgba_height};
    return std::pair<uint32_t, uint32_t>{16, 16};
  };
  // The game's own full-colour pictures first (they win over the source's): each at the map's
  // size times the least of 1, 2, 4 or 8 that holds it (8 at most), read at each texel's centre,
  // its colour into the atlas (glowing where the picture marks it: `MapPicture::glow`) and its
  // alpha into the cover.
  std::vector<std::vector<uint8_t>> own_cover(entries);
  std::vector<bool> shines_of(n_tex, false);  // its alpha is MapPicture::shine's
  for (size_t r = 0; r < reflections.size(); ++r) {
    own[n_tex + r] = reflections[r]->reflection;
    for (size_t at = 3; at < own[n_tex + r].size(); at += 4) own[n_tex + r][at] = 0;  // no glow
  }
  for (size_t i = 0; i < m.textures.size() && i < mips.size(); ++i) {
    const MapPicture& p = mips[i];
    if (p.rgba.empty() || p.rgba_width == 0 || p.rgba_height == 0 ||
        p.rgba.size() != size_t(p.rgba_width) * p.rgba_height * 4)
      continue;
    const auto [w, h] = size_of(i);
    uint32_t k = 1;
    while (k < 8 && (w * k < p.rgba_width || h * k < p.rgba_height)) k *= 2;
    const uint32_t tw = w * k, th = h * k;
    std::vector<uint8_t> rgba(size_t(tw) * th * 4), cover(size_t(tw) * th);
    const bool lights = p.glow.size() == size_t(p.rgba_width) * p.rgba_height;  // its glow marks
    const bool shine = !lights && p.shine.size() == size_t(p.rgba_width) * p.rgba_height;
    shines_of[i] = shine;
    for (uint32_t y = 0; y < th; ++y) {
      const uint32_t sy = uint32_t((uint64_t(y) * 2 + 1) * p.rgba_height / (uint64_t(th) * 2));
      for (uint32_t x = 0; x < tw; ++x) {
        const uint32_t sx = uint32_t((uint64_t(x) * 2 + 1) * p.rgba_width / (uint64_t(tw) * 2));
        const uint8_t* src = &p.rgba[(size_t(sy) * p.rgba_width + sx) * 4];
        uint8_t* dst = &rgba[(size_t(y) * tw + x) * 4];
        dst[0] = src[0], dst[1] = src[1], dst[2] = src[2];
        dst[3] = shine ? p.shine[size_t(sy) * p.rgba_width + sx]
                 : lights && p.glow[size_t(sy) * p.rgba_width + sx] > 127 ? 255
                                                                          : 0;
        cover[size_t(y) * tw + x] = src[3];
      }
    }
    own[i] = std::move(rgba);
    own_cover[i] = std::move(cover);
    scale_of[i] = k;
  }
  for (size_t i = 0; i < m.textures.size() && source.replace; ++i) {
    if (i >= mips.size() || !mips[i].level[0] || !own[i].empty()) continue;
    // The sky and the liquids are left to the pack whatever their names: the map says which they
    // are (29 by a name's mark, 38 by its flags), and the renderers draw them their own way.
    if (m.textures[i].sky || m.textures[i].liquid != Liquid::none) continue;
    const auto [w, h] = size_of(i);
    std::vector<uint8_t> rgba;
    if (!source.replace(source.user, m.textures[i].name, w, h, {mips[i].level[0], size_t(w) * h},
                        palette, &rgba))
      continue;
    for (uint32_t k : {1u, 2u, 4u, 8u}) {
      if (rgba.size() == size_t(w) * k * h * k * 4) {
        own[i] = std::move(rgba);
        scale_of[i] = k;
        break;
      }
    }
    // Its relief, at the picture's size.
    std::vector<uint8_t> relief;
    if (!own[i].empty() && source.surface &&
        source.surface(source.user, m.textures[i].name, w * scale_of[i], h * scale_of[i],
                       &relief) &&
        relief.size() == own[i].size())
      own_surface[i] = std::move(relief);
  }
  {
    // A cycle's frames (its main and alternate ones) at one scale, or none replaced.
    for (const TextureSet& set : anims.sets) {
      if (set.random) continue;
      std::vector<uint32_t> members = set.frames;
      members.insert(members.end(), set.alt.begin(), set.alt.end());
      bool same = true;
      for (size_t i : members) same = same && scale_of[i] == scale_of[members[0]];
      if (same) continue;
      for (size_t i : members) {
        own[i].clear();
        own_surface[i].clear();
        shines_of[i] = false;
        own_cover[i].clear();
        scale_of[i] = 1;
      }
    }
  }
  const bool scaled =
      std::any_of(scale_of.begin(), scale_of.end(), [](uint32_t k) { return k > 1; });
  s.textures.mips = scaled ? 6 : 4;
  const uint32_t align = 1u << (s.textures.mips - 1);
  {
    std::vector<size_t> order(entries);
    std::iota(order.begin(), order.end(), size_t{0});
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
      return size_of(a).second * scale_of[a] > size_of(b).second * scale_of[b];
    });
    // The narrowest atlas, 2048 texels and up, whose height stays in a GPU's limits.
    uint32_t width = 2048;
    for (;; width *= 2) {
      Shelf shelf(width);
      for (size_t i : order) {
        const auto [w, h] = size_of(i);
        placed[i].w = w * scale_of[i];
        placed[i].h = h * scale_of[i];
        shelf.place(up_to(placed[i].w, align), up_to(placed[i].h, align), &placed[i].x,
                    &placed[i].y);
      }
      s.textures.height = up_to(std::max(shelf.height(), align), align);
      if (s.textures.height <= 8192 || width >= 8192) break;
    }
    s.textures.width = width;
    // Each texture's levels as RGBA: the map's own through the palette (its own mips where the file
    // has them), or the source's; the levels past those halved from the one above.
    const uint32_t levels = s.textures.mips;
    // The palette's last 32 colours glow (29 and BSP2); a 38 map's texels are all lit by their
    // light, and its lamps' bright texels glow when the source asks (`TextureSource::lamps`).
    const bool glows = m.family == Family::v29 || m.family == Family::bsp2;
    std::vector<std::vector<std::vector<uint8_t>>> rgba(placed.size(),
                                                        std::vector<std::vector<uint8_t>>(levels));
    // Each texture's cover at level 0 (empty: solid): a full-colour picture's alpha, or a fence
    // texture's index 255.
    std::vector<std::vector<uint8_t>> cover0(placed.size());
    for (size_t i = 0; i < placed.size(); ++i) {
      if (!own_cover[i].empty()) {
        cover0[i] = std::move(own_cover[i]);
      } else if (i < mips.size() && mips[i].level[0] && !m.textures[i].name.empty() &&
                 m.textures[i].name[0] == '{') {
        // At the texture's rectangle (the map's size times its scale), each index read nearest.
        const auto [w, h] = size_of(i);
        const uint32_t k = scale_of[i];
        cover0[i].resize(size_t(w) * k * h * k);
        bool any = false;
        for (uint32_t y = 0; y < h * k; ++y)
          for (uint32_t x = 0; x < w * k; ++x) {
            const bool hole = mips[i].level[0][size_t(y / k) * w + x / k] == 255;
            cover0[i][size_t(y) * w * k + x] = hole ? 0 : 255;
            any = any || hole;
          }
        if (!any) cover0[i].clear();
      }
    }
    // The palette indices beside the colours, while every texture is the map's own (no picture
    // replaced or scaled): the software look's (Scene::palette_indices).
    const bool indexed =
        !scaled && std::all_of(own.begin(), own.end(),
                               [](const std::vector<uint8_t>& v) { return v.empty(); });
    std::vector<std::vector<std::vector<uint8_t>>> index_of(
        indexed ? placed.size() : 0, std::vector<std::vector<uint8_t>>(levels));
    for (size_t i = 0; i < placed.size(); ++i) {
      const Placed& p = placed[i];
      const bool replaced = !own[i].empty();
      if (replaced) rgba[i][0] = std::move(own[i]);
      for (uint32_t k = replaced ? 1 : 0; k < levels; ++k) {
        const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
        rgba[i][k].assign(size_t(tw) * th * 4, 0);
        if (replaced || k >= 4 || (p.w >> k) == 0 || (p.h >> k) == 0) {
          halve(rgba[i][k - 1], std::max(p.w >> (k - 1), 1u), std::max(p.h >> (k - 1), 1u),
                rgba[i][k], tw, th);
          continue;
        }
        const bool has = i < mips.size() && mips[i].level[k];
        if (indexed) index_of[i][k].assign(size_t(tw) * th, 0);
        for (uint32_t y = 0; y < th; ++y) {
          for (uint32_t x = 0; x < tw; ++x) {
            // A missing texture: a grey check.
            const uint8_t idx = has ? mips[i].level[k][size_t(y) * tw + x]
                                    : uint8_t((((x << k) >> 3) ^ ((y << k) >> 3)) & 1 ? 8 : 12);
            uint8_t* t = &rgba[i][k][(size_t(y) * tw + x) * 4];
            t[0] = palette[idx * 3 + 0];
            t[1] = palette[idx * 3 + 1];
            t[2] = palette[idx * 3 + 2];
            t[3] = glows && idx >= 224 && idx != 255 ? 255 : idx == 0 ? 1 : 0;
            if (indexed) index_of[i][k][size_t(y) * tw + x] = idx;
          }
        }
      }
    }
    for (size_t i = 0; i < n_tex && source.lamps; ++i)
      if (m.textures[i].lamp > 0 && !m.textures[i].sky) mark_lamp(rgba[i]);
    if (s.sky_texture < placed.size() && !rgba[s.sky_texture][0].empty())
      s.sky_colours =
          sky_colours_of(rgba[s.sky_texture][0], placed[s.sky_texture].w, placed[s.sky_texture].h);
    // The textures a second time as a 3D-card renderer uploaded them (TextureSource::box_gamma):
    // level 0 through the gamma, each level under it the mean of the four texels above.
    const bool boxed = source.box_gamma > 0 && s.textures.height * 2 <= 8192;
    std::vector<std::vector<std::vector<uint8_t>>> box(boxed ? placed.size() : 0,
                                                       std::vector<std::vector<uint8_t>>(levels));
    if (boxed) {
      uint8_t ramp[256];
      for (int c = 0; c < 256; ++c)
        ramp[c] = uint8_t(std::clamp(
            std::floor(std::pow((c + 1) / 256.0, source.box_gamma) * 255.0 + 0.5), 0.0, 255.0));
      for (size_t i = 0; i < placed.size(); ++i) {
        const Placed& p = placed[i];
        box[i][0] = rgba[i][0];
        for (size_t at = 0; at < box[i][0].size(); ++at)
          if (at % 4 != 3) box[i][0][at] = ramp[box[i][0][at]];
        for (uint32_t k = 1; k < levels; ++k) {
          const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
          halve(box[i][k - 1], std::max(p.w >> (k - 1), 1u), std::max(p.h >> (k - 1), 1u),
                box[i][k], tw, th);
          // the marks a texel's alpha carries stay the level's own
          for (size_t at = 3; at < box[i][k].size(); at += 4) box[i][k][at] = rgba[i][k][at];
        }
      }
      s.box_row = s.textures.height;
      s.textures.height *= 2;
    }
    for (uint32_t k = 0; k < levels; ++k) {
      const uint32_t w = s.textures.width >> k, h = s.textures.height >> k;
      std::vector<uint8_t> level(size_t(w) * h * 4, 0);
      for (size_t i = 0; i < placed.size(); ++i) {
        const Placed& p = placed[i];
        const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
        for (uint32_t y = 0; y < th; ++y) {
          std::memcpy(&level[((size_t((p.y >> k) + y) * w) + (p.x >> k)) * 4],
                      &rgba[i][k][size_t(y) * tw * 4], size_t(tw) * 4);
          if (boxed)
            std::memcpy(&level[((size_t(((p.y + s.box_row) >> k) + y) * w) + (p.x >> k)) * 4],
                        &box[i][k][size_t(y) * tw * 4], size_t(tw) * 4);
        }
      }
      s.textures.levels.push_back(std::move(level));
    }
    if (indexed) {
      s.palette_indices.width = s.textures.width;
      s.palette_indices.height = s.textures.height;
      s.palette_indices.mips = levels;
      for (uint32_t k = 0; k < levels; ++k) {
        const uint32_t w = s.textures.width >> k, h = s.textures.height >> k;
        std::vector<uint8_t> level(size_t(w) * h, 0);
        for (size_t i = 0; i < placed.size(); ++i) {
          const Placed& p = placed[i];
          const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
          if (index_of[i][k].size() != size_t(tw) * th) continue;
          for (uint32_t y = 0; y < th; ++y)
            std::memcpy(&level[(size_t((p.y >> k) + y) * w) + (p.x >> k)],
                        &index_of[i][k][size_t(y) * tw], tw);
        }
        s.palette_indices.levels.push_back(std::move(level));
      }
    }
    // The cover in the same places: solid where a texture has none, each one's mips averaged.
    if (std::any_of(cover0.begin(), cover0.end(),
                    [](const std::vector<uint8_t>& v) { return !v.empty(); })) {
      s.cover.width = s.textures.width;
      s.cover.height = s.textures.height;
      s.cover.mips = levels;
      for (uint32_t k = 0; k < levels; ++k)
        s.cover.levels.emplace_back(size_t(s.cover.width >> k) * (s.cover.height >> k), 255);
      for (size_t i = 0; i < placed.size(); ++i) {
        if (cover0[i].empty()) continue;
        const Placed& p = placed[i];
        std::vector<uint8_t> above = std::move(cover0[i]), here;
        for (uint32_t k = 0; k < levels; ++k) {
          const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
          if (k > 0) {
            const uint32_t pw = std::max(p.w >> (k - 1), 1u), ph = std::max(p.h >> (k - 1), 1u);
            here.assign(size_t(tw) * th, 0);
            for (uint32_t y = 0; y < th; ++y)
              for (uint32_t x = 0; x < tw; ++x) {
                uint32_t sum = 0;
                for (uint32_t dy = 0; dy < 2; ++dy)
                  for (uint32_t dx = 0; dx < 2; ++dx)
                    sum += above[size_t(std::min(y * 2 + dy, ph - 1)) * pw +
                                 std::min(x * 2 + dx, pw - 1)];
                here[size_t(y) * tw + x] = uint8_t((sum + 2) / 4);
              }
            above.swap(here);
          }
          std::vector<uint8_t>& level = s.cover.levels[k];
          const uint32_t w = s.cover.width >> k;
          for (uint32_t y = 0; y < th; ++y)
            std::memcpy(&level[(size_t((p.y >> k) + y) * w) + (p.x >> k)], &above[size_t(y) * tw],
                        tw);
        }
      }
    }
    // The relief in the same places: flat where a texture has none, each one's mips halved.
    if (std::any_of(own_surface.begin(), own_surface.end(),
                    [](const std::vector<uint8_t>& v) { return !v.empty(); })) {
      s.surface.width = s.textures.width;
      s.surface.height = s.textures.height;
      s.surface.mips = levels;
      for (uint32_t k = 0; k < levels; ++k) {
        const uint32_t w = s.surface.width >> k, h = s.surface.height >> k;
        std::vector<uint8_t> level(size_t(w) * h * 4);
        for (size_t t = 0; t < level.size(); t += 4) std::memcpy(&level[t], kFlatSurface, 4);
        s.surface.levels.push_back(std::move(level));
      }
      for (size_t i = 0; i < placed.size(); ++i) {
        if (own_surface[i].empty()) continue;
        const Placed& p = placed[i];
        std::vector<uint8_t> above = std::move(own_surface[i]), here;
        for (uint32_t k = 0; k < levels; ++k) {
          const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
          if (k > 0) {
            halve(above, std::max(p.w >> (k - 1), 1u), std::max(p.h >> (k - 1), 1u), here, tw, th);
            above.swap(here);
          }
          std::vector<uint8_t>& level = s.surface.levels[k];
          const uint32_t w = s.surface.width >> k;
          for (uint32_t y = 0; y < th; ++y)
            std::memcpy(&level[((size_t((p.y >> k) + y) * w) + (p.x >> k)) * 4],
                        &above[size_t(y) * tw * 4], size_t(tw) * 4);
        }
      }
    }
  }

  // ── The lightmap atlas: each face's styles, a layer each, with a luxel's border ──
  struct LmPlace {
    uint32_t x = 0, y = 0;
  };
  std::vector<LmPlace> lm_at(m.lightmaps.size());
  // A 46 MAP'S LIGHT. Its lightmaps are pages many faces share, one style each, and its stored
  // light is lifted as its game shows it (`TextureSource::light_lift`). A face lit by its
  // vertices' colours (its picture's `FaceLight`, or a face with no lightmap) gets luxels of its
  // own: a block of kBlock x kBlock a triangle, the three colours at the middle four's corners
  // and the plane through them carried to the rim, so the atlas's filter gives the triangle the
  // same blend of its corners a vertex colour would.
  const bool paged = m.family == Family::v46;
  constexpr uint32_t kBlock = 4, kStrip = 2048 / kBlock;
  const auto light_of = [&](const Surface& sf) {
    return sf.texture < mips.size() ? mips[sf.texture].light : FaceLight::map;
  };
  const auto by_vertices = [&](const Surface& sf) {
    if (!paged || m.vertex_rgba.size() < m.vertices.size() * 4 || sf.count == 0) return false;
    if (sf.kind == SurfaceKind::sky || sf.kind == SurfaceKind::liquid) return false;
    const FaceLight l = light_of(sf);
    return l == FaceLight::vertices || (l == FaceLight::map && sf.lightmap < 0);
  };
  const auto by_lightmap = [&](const Surface& sf) {
    if (sf.lightmap < 0) return false;
    const FaceLight l = light_of(sf);
    return !paged || l == FaceLight::map || l == FaceLight::map_or_full;
  };
  std::vector<uint32_t> first_block(m.surfaces.size(), UINT32_MAX);  // of a face lit by vertices
  std::vector<LmPlace> strips;                                       // kStrip blocks each
  {
    Shelf shelf(2048);
    for (size_t i = 0; i < m.lightmaps.size(); ++i) {
      shelf.place(m.lightmaps[i].width + 2, m.lightmaps[i].height + 2, &lm_at[i].x, &lm_at[i].y);
    }
    uint32_t blocks = 0;
    for (size_t si = 0; si < m.surfaces.size(); ++si) {
      if (!by_vertices(m.surfaces[si])) continue;
      first_block[si] = blocks;
      blocks += m.surfaces[si].count / 3;
    }
    strips.resize((blocks + kStrip - 1) / kStrip);
    for (LmPlace& strip : strips) shelf.place(2048, kBlock, &strip.x, &strip.y);
    s.light_layers = 1;
    for (const Surface& sf : m.surfaces) {
      if (sf.lightmap >= 0) s.light_layers = std::max<uint32_t>(s.light_layers, sf.styles);
    }
    const uint32_t layer = std::max(shelf.height(), 4u);
    s.light.width = 2048;
    s.light.height = layer * s.light_layers;
    std::vector<uint8_t> level(size_t(s.light.width) * s.light.height * 4, 0);
    if (paged) s.full_light = double(1 << std::clamp(source.light_lift, 0, 8));
    // A 46 map's pages, each once, with a luxel's border.
    for (size_t i = 0; paged && i < m.lightmaps.size(); ++i) {
      const Lightmap& l = m.lightmaps[i];
      for (uint32_t y = 0; y < l.height + 2; ++y) {
        for (uint32_t x = 0; x < l.width + 2; ++x) {
          const uint32_t sx = std::clamp(x, 1u, l.width) - 1, sy = std::clamp(y, 1u, l.height) - 1;
          const size_t from = l.offset + (size_t(sy) * l.width + sx) * 3;
          uint8_t* to = &level[((size_t(lm_at[i].y + y) * s.light.width) + lm_at[i].x + x) * 4];
          if (from + 2 < m.light_rgb.size()) lift_light(&m.light_rgb[from], source.light_lift, to);
          to[3] = 255;
        }
      }
    }
    // And the blocks of its faces lit by their vertices.
    for (size_t si = 0; si < m.surfaces.size(); ++si) {
      if (first_block[si] == UINT32_MAX) continue;
      const Surface& sf = m.surfaces[si];
      for (uint32_t t = 0; t < sf.count / 3; ++t) {
        const uint32_t block = first_block[si] + t;
        const LmPlace& strip = strips[block / kStrip];
        int corner[3][3];
        for (int c = 0; c < 3; ++c) {
          uint8_t lifted[3];
          lift_light(&m.vertex_rgba[size_t(m.indices[sf.first + t * 3 + uint32_t(c)]) * 4],
                     source.light_lift, lifted);
          for (int k = 0; k < 3; ++k) corner[c][k] = lifted[k];
        }
        for (uint32_t y = 0; y < kBlock; ++y) {
          for (uint32_t x = 0; x < kBlock; ++x) {
            uint8_t* to = &level[((size_t(strip.y + y) * s.light.width) + strip.x +
                                  size_t(block % kStrip) * kBlock + x) *
                                 4];
            for (int k = 0; k < 3; ++k) {
              const int along = (int(x) - 1) * (corner[1][k] - corner[0][k]);
              const int up = (int(y) - 1) * (corner[2][k] - corner[0][k]);
              to[k] = uint8_t(std::clamp(corner[0][k] + along + up, 0, 255));
            }
            to[3] = 255;
          }
        }
      }
    }
    for (const Surface& sf : m.surfaces) {
      if (sf.lightmap < 0 || paged) continue;
      const size_t i = size_t(sf.lightmap);
      const Lightmap& l = m.lightmaps[i];
      const size_t one = size_t(l.width) * l.height * 3;  // one style's bytes
      for (uint32_t k = 0; k < sf.styles; ++k) {
        for (uint32_t y = 0; y < l.height + 2; ++y) {
          for (uint32_t x = 0; x < l.width + 2; ++x) {
            const uint32_t sx = std::clamp(x, 1u, l.width) - 1,
                           sy = std::clamp(y, 1u, l.height) - 1;
            const size_t from = l.offset + one * k + (size_t(sy) * l.width + sx) * 3;
            const size_t to =
                ((size_t(k * layer + lm_at[i].y + y) * s.light.width) + lm_at[i].x + x) * 4;
            for (int c = 0; c < 3; ++c)
              level[to + size_t(c)] =
                  from + 2 < m.light_rgb.size() ? m.light_rgb[from + size_t(c)] : 0;
            level[to + 3] = 255;
          }
        }
      }
    }
    s.light.levels.push_back(std::move(level));
  }

  // ── The animated textures: each cycle's main frames together (anim.hpp) ──
  std::vector<uint32_t> anim_of(m.textures.size(), 0);
  {
    for (const TextureSet& set : anims.sets) {
      // A cycle of two frames or more; an alternate cycle alone (its frames stand in for the
      // main ones) and a random set are drawn still.
      if (set.random || set.frames.size() < 2 || anims.is_alt[set.frames[0]]) continue;
      const std::vector<uint32_t>& frames = set.frames;
      const auto count = uint32_t(std::min<size_t>(frames.size(), 127));  // seven bits a count
      const uint32_t first = uint32_t(s.frames.size());
      for (uint32_t k = 0; k < count; ++k) {
        const Placed& p = placed[size_t(frames[k])];
        s.frames.push_back({float(p.x), float(p.y), float(p.w), float(p.h)});
      }
      for (uint32_t k = 0; k < count; ++k) {
        // Each frame starts the sequence at its own place, as the map names it.
        anim_of[size_t(frames[k])] = first | (count << 16) | (k << 24);
      }
    }
  }

  // The reflections' pictures as frames of their own (DrawVertex::kind's kKindReflectShift).
  const uint32_t first_reflection = uint32_t(s.frames.size());
  for (size_t r = 0; r < reflections.size(); ++r) {
    const Placed& p = placed[n_tex + r];
    s.frames.push_back({float(p.x), float(p.y), float(p.w), float(p.h)});
  }

  // ── Which models are hidden (the triggers), by the entities that name them ──
  std::vector<bool> hidden(m.models.size(), false);
  for (const Entity& e : m.entities) {
    const std::string& model = e.get("model");
    if (model.size() > 1 && model[0] == '*' && e.get("classname").rfind("trigger_", 0) == 0) {
      const size_t i = size_t(std::atoi(model.c_str() + 1));
      if (i < hidden.size()) hidden[i] = true;
    }
  }
  std::vector<int32_t> model_of(m.surfaces.size(), 0);
  for (size_t mi = 0; mi < m.models.size(); ++mi) {
    const Model& md = m.models[mi];
    for (uint32_t k = 0; k < md.surface_count && md.first_surface + k < m.surfaces.size(); ++k)
      model_of[md.first_surface + k] = int32_t(mi);
  }

  // ── The vertices, a surface's own, and the liquids' tops ──
  for (int k = 0; k < 3; ++k) s.mins[k] = 1e30, s.maxs[k] = -1e30;
  struct Top {
    Kind kind;
    double level, box[4], area, centre[2];
    float alpha;  // its texture's (Texture::alpha)
  };
  std::vector<Top> tops;
  std::vector<Portal> faces;  // the teleporters' faces, merged into panels below
  s.face_runs.assign(m.surfaces.size(), {0, 0});
  s.model_vertices.assign(m.models.size(), {UINT32_MAX, 0});
  for (size_t si = 0; si < m.surfaces.size(); ++si) {
    const Surface& sf = m.surfaces[si];
    Kind kind = kSolid;
    // Not drawn: its model is hidden, or its game's reader says so of a plain face's picture
    // (MapPicture::hidden).
    const bool plain = sf.kind != SurfaceKind::sky && sf.kind != SurfaceKind::liquid;
    if (hidden[size_t(model_of[si])] ||
        (plain && sf.texture < mips.size() && mips[sf.texture].hidden))
      kind = kHidden;
    else if (sf.kind == SurfaceKind::sky)
      kind = kSky;
    else if (sf.kind == SurfaceKind::liquid) {
      kind = kind_of(m.textures[sf.texture].liquid);
      // A warped face that is no liquid's keeps its map's see-through mark (a 38 map's
      // translucency flags on a detail brush): warped and see-through at once.
      if (const float a = m.textures[sf.texture].alpha; kind == kWarp && a >= 0 && a < 1)
        kind = a < 0.5f ? kWarpGlassThin : kWarpGlass;
    } else if (const float a = sf.texture < mips.size() && mips[sf.texture].opacity >= 0
                                   ? mips[sf.texture].opacity
                                   : m.textures[sf.texture].alpha;
               a >= 0 && a < 1)
      kind = a < 0.5f ? kGlassThin : kGlass;
    const bool glass = kind == kGlass || kind == kGlassThin;  // drawn as painted, no lightmap
    const Placed& p = placed[sf.texture];
    const bool mapped = by_lightmap(sf) && !glass;
    const LmPlace* lp = mapped ? &lm_at[size_t(sf.lightmap)] : nullptr;
    const Lightmap* lmap = mapped ? &m.lightmaps[size_t(sf.lightmap)] : nullptr;
    // A face lit by its vertices (a 46 map's): its luxel blocks, a triangle each.
    const bool blocked = first_block[si] != UINT32_MAX && !glass && kind != kHidden;
    // Texture coordinates in texels: a family that stores whole textures is scaled by the
    // picture's size.
    const auto [texels_w, texels_h] = size_of(sf.texture);
    const float st_scale[2] = {
        float(scale_of[sf.texture]) * (m.st_texels ? 1.0f : float(texels_w)),
        float(scale_of[sf.texture]) * (m.st_texels ? 1.0f : float(texels_h))};
    // A plain face the light step left without a lightmap, on a version 29 or BSP2 map that has
    // lighting, gets no light at all: the light that reached it was none. Drawn black, as the
    // original game draws it (e4m4's start looks into a dark hall lit only by its flames). Quake
    // II's faces with no lightmap are its special ones, drawn lit full.
    const bool unlit = sf.lightmap < 0 && kind == kSolid && !m.light_rgb.empty() &&
                       (m.family == Family::v29 || m.family == Family::bsp2);
    // The surface's vertices: the indices are fanned over a face's own run of vertices.
    uint32_t lo = UINT32_MAX, hi = 0;
    for (uint32_t i = sf.first; i < sf.first + sf.count; ++i) {
      lo = std::min(lo, m.indices[i]);
      hi = std::max(hi, m.indices[i]);
    }
    if (sf.count == 0) continue;
    const uint32_t base = uint32_t(s.vertices.size());
    double box[4] = {1e30, 1e30, -1e30, -1e30}, level = 0;
    bool up = true;
    // The face's corners and triangles: the map's own, or a liquid's cut on the grid the 3D-card
    // look ripples it by (TextureSource::warp_grid; a cut's corner made of the face's first).
    std::vector<Vertex> corners(m.vertices.begin() + lo, m.vertices.begin() + hi + 1);
    std::vector<uint32_t> fan(m.indices.begin() + sf.first,
                              m.indices.begin() + sf.first + sf.count);
    for (uint32_t& i : fan) i -= lo;
    // The map vertex each corner was made from, and a blocked face's luxel a corner.
    std::vector<uint32_t> made_from(corners.size());
    std::iota(made_from.begin(), made_from.end(), lo);
    std::vector<std::array<float, 2>> luxel;
    if (blocked) {
      // No corner is shared: each triangle reads its own block.
      std::vector<Vertex> apart;
      apart.reserve(fan.size());
      made_from.clear();
      for (size_t i = 0; i < fan.size(); ++i) {
        apart.push_back(corners[fan[i]]);
        made_from.push_back(lo + fan[i]);
        const uint32_t block = first_block[si] + uint32_t(i / 3);
        const LmPlace& strip = strips[block / kStrip];
        const float x = float(strip.x + (block % kStrip) * kBlock) + (i % 3 == 1 ? 2.5f : 1.5f);
        const float y = float(strip.y) + (i % 3 == 2 ? 2.5f : 1.5f);
        luxel.push_back({x / float(s.light.width), y / float(s.light.height)});
        fan[i] = uint32_t(i);
      }
      corners = std::move(apart);
    }
    bool cut = false;
    if (source.warp_grid > 0 && sf.kind == SurfaceKind::liquid && kind != kHidden) {
      std::vector<WarpPoint> outline(corners.size()), points;
      for (size_t i = 0; i < corners.size(); ++i) {
        std::copy_n(corners[i].pos, 3, outline[i].pos);
        std::copy_n(corners[i].st, 2, outline[i].st);
      }
      std::vector<uint32_t> pieces;
      warp_grid(outline, float(source.warp_grid), source.warp_centre, &points, &pieces);
      if (!pieces.empty()) {
        const Vertex first = corners[0];
        corners.assign(points.size(), first);
        for (size_t i = 0; i < points.size(); ++i) {
          std::copy_n(points[i].pos, 3, corners[i].pos);
          std::copy_n(points[i].st, 2, corners[i].st);
        }
        fan = std::move(pieces);
        cut = true;
        s.warp_grid = true;
        s.warp_reach = float(source.warp_reach);
      }
    }
    for (uint32_t c = 0; c < uint32_t(corners.size()); ++c) {
      const uint32_t v = cut ? lo : made_from[c];
      const Vertex& x = corners[c];
      DrawVertex d{};
      double e[3];
      to_engine(x.pos, e);
      for (int k = 0; k < 3; ++k) d.pos[k] = float(e[k]);
      d.nrm[0] = x.nrm[0];
      d.nrm[1] = x.nrm[2];
      d.nrm[2] = x.nrm[1];
      d.st[0] = x.st[0] * st_scale[0];
      d.st[1] = x.st[1] * st_scale[1];
      if (blocked) {
        d.lm[0] = luxel[c][0];
        d.lm[1] = luxel[c][1];
      } else if (lp && lmap) {
        d.lm[0] = (float(lp->x) + 1 + x.lm[0] * float(lmap->width)) / float(s.light.width);
        d.lm[1] = (float(lp->y) + 1 + x.lm[1] * float(lmap->height)) / float(s.light.height);
      } else if (unlit) {
        d.lm[0] = d.lm[1] = -2;  // a lit Quake map's plain face with no lightmap: dark
      } else {
        d.lm[0] = d.lm[1] = -1;  // no lightmap: lit full (a liquid, the sky)
        // a liquid's face its map marks see-through: its opacity (bsp_draw.hpp's face_alpha)
        if (const float a = m.textures[sf.texture].alpha; sf.kind == SurfaceKind::liquid &&
                                                          kind != kHidden && kind != kWarpGlass &&
                                                          kind != kWarpGlassThin && a >= 0 && a < 1)
          d.lm[1] = a;
      }
      d.rect[0] = float(p.x);
      d.rect[1] = float(p.y);
      d.rect[2] = float(p.w);
      d.rect[3] = float(p.h);
      d.kind = kind;
      d.source = v;
      d.lm2[0] = d.lm2[1] = -1;
      d.styles = 0xffffffffu;
      if (paged && (lp || blocked)) {
        d.styles = 0xffffff00u;  // one layer, always on
      } else if (lp) {
        for (uint32_t k = 0; k < sf.styles; ++k)
          d.styles &= ~(uint32_t(255 - sf.style[k]) << (8 * k));
      }
      d.anim = anim_of[sf.texture] | (sf.flowing && kind != kSky ? kAnimFlowing : 0u);
      s.vertices.push_back(d);
      if (shines_of[sf.texture] && kind == kSolid) {
        const MapPicture& pic = mips[sf.texture];
        const uint32_t r = reflection_of[sf.texture];
        uint32_t mark = kKindFinish;
        if (r != UINT32_MAX)
          mark |= ((first_reflection + r + 1) << kKindReflectShift) |
                  (pic.reflection_lit ? kKindReflectLit : 0u);
        else
          mark |= kKindShines;
        s.marks.resize(s.vertices.size(), 0);
        s.marks.back() = mark;
      }
      if (model_of[si] == 0) {
        for (int k = 0; k < 3; ++k)
          s.mins[k] = std::min(s.mins[k], e[k]), s.maxs[k] = std::max(s.maxs[k], e[k]);
      }
      box[0] = std::min(box[0], e[0]);
      box[1] = std::min(box[1], e[2]);
      box[2] = std::max(box[2], e[0]);
      box[3] = std::max(box[3], e[2]);
      level = e[1];
      up = up && d.nrm[1] > 0.95f;
    }
    double area = 0;
    if (size_t(model_of[si]) < s.model_vertices.size()) {
      auto& run = s.model_vertices[size_t(model_of[si])];
      run[0] = std::min(run[0], base);
      run[1] = std::max(run[1], uint32_t(s.vertices.size()));
    }
    s.face_runs[si] = {uint32_t(s.indices.size()), uint32_t(fan.size())};
    for (const uint32_t i : fan) s.indices.push_back(base + i);
    for (size_t i = 0; i + 2 < fan.size(); i += 3) {
      const DrawVertex& a = s.vertices[base + fan[i]];
      const DrawVertex& b = s.vertices[base + fan[i + 1]];
      const DrawVertex& c = s.vertices[base + fan[i + 2]];
      const double ux = b.pos[0] - a.pos[0], uz = b.pos[2] - a.pos[2];
      const double vx = c.pos[0] - a.pos[0], vz = c.pos[2] - a.pos[2];
      area += 0.5 * std::fabs(ux * vz - uz * vx);
    }
    s.counts[std::min<uint32_t>(kind, kKinds - 1)] += uint32_t(fan.size()) / 3;
    if (kind == kTele && base < s.vertices.size()) {
      // A teleporter's face: its box and the way it faces, level; panels merge after the loop.
      const float* nv = s.vertices[base].nrm;
      const double hl = std::sqrt(double(nv[0]) * nv[0] + double(nv[2]) * nv[2]);
      if (hl > 0.5) {
        Portal f;
        f.normal[0] = nv[0] / hl;
        f.normal[2] = nv[2] / hl;
        f.normal[1] = 0;
        double flo[3] = {1e30, 1e30, 1e30}, fhi[3] = {-1e30, -1e30, -1e30};
        for (uint32_t v = base; v < uint32_t(s.vertices.size()); ++v)
          for (int k = 0; k < 3; ++k) {
            flo[k] = std::min(flo[k], double(s.vertices[v].pos[k]));
            fhi[k] = std::max(fhi[k], double(s.vertices[v].pos[k]));
          }
        for (int k = 0; k < 3; ++k) f.centre[k] = 0.5 * (flo[k] + fhi[k]);
        f.width =
            std::abs(f.normal[2]) * (fhi[0] - flo[0]) + std::abs(f.normal[0]) * (fhi[2] - flo[2]);
        f.height = fhi[1] - flo[1];
        f.area = f.width * f.height;
        faces.push_back(f);
      }
    }
    if ((kind == kWater || kind == kSlime || kind == kLava) && up && model_of[si] == 0) {
      double cx = 0, cz = 0;
      for (uint32_t v = base; v < uint32_t(s.vertices.size()); ++v) {
        cx += s.vertices[v].pos[0];
        cz += s.vertices[v].pos[2];
      }
      const double nv = double(s.vertices.size() - base);
      // A top has the liquid under it and the air over it (the underside of a raised tank's
      // water faces up too, with the water over it).
      // A liquid's cell in any family (survey.hpp's `leaf_cell`).
      const auto liquid = [&](double dy) {
        const float f[3] = {float(cx / nv / kUnitM), float(cz / nv / kUnitM),
                            float((level + dy) / kUnitM)};
        const Cell c = leaf_cell(m, m.leaves[leaf_at(m, f)]);
        return c == Cell::water || c == Cell::slime || c == Cell::lava;
      };
      if (!liquid(-0.1) || liquid(0.1)) continue;
      tops.push_back(Top{kind,
                         level,
                         {box[0], box[1], box[2], box[3]},
                         area,
                         {cx / nv, cz / nv},
                         m.textures[sf.texture].alpha});
    }
  }
  for (auto& run : s.model_vertices)
    if (run[0] >= run[1]) run = {0, 0};

  // ── The tops grouped: one kind, one level, boxes that touch ──
  // A group whose box is more than kPoolFilled times what its tops cover is split into rectangles,
  // two tops joined while their box is at most kRectFilled times theirs (an edge's rounding).
  constexpr double kPoolFilled = 1.15, kRectFilled = 1.02;
  std::vector<size_t> parent(tops.size());
  std::iota(parent.begin(), parent.end(), size_t{0});
  const auto root = [&](size_t i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
  };
  for (size_t i = 0; i < tops.size(); ++i) {
    for (size_t j = i + 1; j < tops.size(); ++j) {
      const Top& a = tops[i];
      const Top& b = tops[j];
      if (a.kind != b.kind || std::fabs(a.level - b.level) > 0.02) continue;
      const double g = 0.05;
      if (a.box[0] > b.box[2] + g || b.box[0] > a.box[2] + g || a.box[1] > b.box[3] + g ||
          b.box[1] > a.box[3] + g)
        continue;
      parent[root(i)] = root(j);
    }
  }
  // Whether a surface drawn over `box` at the tops' level shows only where the tops `mem` lie:
  // where none does, the liquid going on under a cover (a bridge over it, a pillar standing in
  // it) or a wall at the level hides it. A floor open below the level (e1m6's walkway) does not.
  const auto box_of = [&](const std::vector<size_t>& mem, double box[4]) {
    box[0] = box[1] = 1e30;
    box[2] = box[3] = -1e30;
    for (const size_t i : mem) {
      for (int k = 0; k < 2; ++k) box[k] = std::min(box[k], tops[i].box[k]);
      for (int k = 2; k < 4; ++k) box[k] = std::max(box[k], tops[i].box[k]);
    }
  };
  const auto closed_over = [&](const std::vector<size_t>& mem, const double box[4]) {
    const double level = tops[mem[0]].level;
    const auto covered = [&](double x, double z) {
      for (const size_t i : mem) {
        const double* b = tops[i].box;
        if (x >= b[0] && x <= b[2] && z >= b[1] && z <= b[3]) return true;
      }
      const auto cell = [&](double dy) {
        const float f[3] = {float(x / kUnitM), float(z / kUnitM), float((level + dy) / kUnitM)};
        return leaf_cell(m, m.leaves[leaf_at(m, f)]);
      };
      const Cell under = cell(-0.1);
      return cell(0.05) == Cell::solid || under == Cell::water || under == Cell::slime ||
             under == Cell::lava;
    };
    double step = 0.25;
    while ((box[2] - box[0]) * (box[3] - box[1]) / (step * step) > 40000) step *= 1.5;
    const int nx = int((box[2] - box[0]) / step) + 1, nz = int((box[3] - box[1]) / step) + 1;
    for (int i = 0; i < nx; ++i)
      for (int j = 0; j < nz; ++j)
        if (!covered(std::min(box[0] + (i + 0.5) * step, box[2]),
                     std::min(box[1] + (j + 0.5) * step, box[3])))
          return false;
    return true;
  };
  // Pools of one kind and level a few metres apart (a room's water parted by pillars or a
  // walkway's piers) are one body where the surface between them is hidden: every body is one
  // of the few the renderer draws, and a pool left without one shows the rooms under it.
  {
    constexpr double kNearPools = 10;  // m
    for (bool joined = true; joined;) {
      joined = false;
      std::vector<std::vector<size_t>> members(tops.size());
      for (size_t i = 0; i < tops.size(); ++i) members[root(i)].push_back(i);
      for (size_t r = 0; r < tops.size() && !joined; ++r) {
        if (members[r].empty()) continue;
        double rb[4];
        box_of(members[r], rb);
        for (size_t q = r + 1; q < tops.size() && !joined; ++q) {
          if (members[q].empty() || tops[q].kind != tops[r].kind ||
              std::fabs(tops[q].level - tops[r].level) > 0.02)
            continue;
          double qb[4];
          box_of(members[q], qb);
          if (rb[0] > qb[2] + kNearPools || qb[0] > rb[2] + kNearPools ||
              rb[1] > qb[3] + kNearPools || qb[1] > rb[3] + kNearPools)
            continue;
          std::vector<size_t> both = members[r];
          both.insert(both.end(), members[q].begin(), members[q].end());
          double jb[4];
          box_of(both, jb);
          if (!closed_over(both, jb)) continue;
          parent[q] = r;
          joined = true;
        }
      }
    }
  }
  // A pool whose box its tops fill only in part (a C of lava round a walkway that lies below it:
  // e1m6's) is drawn as the rectangles its tops make, merged only while their box stays filled, so
  // no surface is drawn over the floor between them; a pool that fills its box, or whose box is
  // hidden where its tops are not, stays one.
  {
    const auto box_area = [](const double b[4]) { return (b[2] - b[0]) * (b[3] - b[1]); };
    std::vector<std::vector<size_t>> members(tops.size());
    for (size_t i = 0; i < tops.size(); ++i) members[root(i)].push_back(i);
    for (std::vector<size_t>& mem : members) {
      if (mem.size() < 2) continue;
      double box[4], filled = 0;
      box_of(mem, box);
      for (const size_t i : mem) filled += box_area(tops[i].box);
      if (box_area(box) <= kPoolFilled * filled || closed_over(mem, box)) continue;
      // Rectangles: each top its own, two merged while their joint box is no bigger than both.
      struct Rect {
        double box[4], area;
        std::vector<size_t> tops;
      };
      std::vector<Rect> rects;
      rects.reserve(mem.size());
      for (const size_t i : mem)
        rects.push_back({{tops[i].box[0], tops[i].box[1], tops[i].box[2], tops[i].box[3]},
                         box_area(tops[i].box),
                         {i}});
      for (bool merged = true; merged;) {
        merged = false;
        for (size_t a = 0; a < rects.size() && !merged; ++a)
          for (size_t c = a + 1; c < rects.size() && !merged; ++c) {
            const double j[4] = {std::min(rects[a].box[0], rects[c].box[0]),
                                 std::min(rects[a].box[1], rects[c].box[1]),
                                 std::max(rects[a].box[2], rects[c].box[2]),
                                 std::max(rects[a].box[3], rects[c].box[3])};
            if (box_area(j) > kRectFilled * (rects[a].area + rects[c].area)) continue;
            for (int k = 0; k < 4; ++k) rects[a].box[k] = j[k];
            rects[a].area += rects[c].area;
            rects[a].tops.insert(rects[a].tops.end(), rects[c].tops.begin(), rects[c].tops.end());
            rects.erase(rects.begin() + static_cast<std::ptrdiff_t>(c));
            merged = true;
          }
      }
      // Each rectangle its own group, rooted at its first top.
      for (const Rect& r : rects)
        for (const size_t i : r.tops) parent[i] = r.tops[0];
    }
  }
  std::vector<int> group(tops.size(), -1);
  for (size_t i = 0; i < tops.size(); ++i) {
    const size_t r = root(i);
    if (group[r] < 0) {
      group[r] = int(s.liquids.size());
      LiquidPatch lp;
      lp.kind = tops[i].kind;
      lp.level = tops[i].level;
      lp.box[0] = lp.box[1] = 1e30;
      lp.box[2] = lp.box[3] = -1e30;
      s.liquids.push_back(lp);
    }
    LiquidPatch& lp = s.liquids[size_t(group[r])];
    lp.box[0] = std::min(lp.box[0], tops[i].box[0]);
    lp.box[1] = std::min(lp.box[1], tops[i].box[1]);
    lp.box[2] = std::max(lp.box[2], tops[i].box[2]);
    lp.box[3] = std::max(lp.box[3], tops[i].box[3]);
    if (tops[i].area > lp.largest) {
      lp.largest = tops[i].area;
      lp.centre[0] = tops[i].centre[0];
      lp.centre[1] = tops[i].centre[1];
    }
    lp.area += tops[i].area;
    lp.alpha = lp.alpha < 0 ? tops[i].alpha : std::min(lp.alpha, tops[i].alpha);
  }
  std::sort(s.liquids.begin(), s.liquids.end(),
            [](const LiquidPatch& a, const LiquidPatch& b) { return a.area > b.area; });

  // ── The teleporters' panels: faces facing one way, in one plane, touching or nearly ──
  {
    struct Box {
      Portal p;
      double lo[3], hi[3];
    };
    std::vector<Box> panels;
    for (const Portal& f : faces) {
      double lo[3], hi[3];
      const double half[3] = {0.5 * f.width * std::abs(f.normal[2]), 0.5 * f.height,
                              0.5 * f.width * std::abs(f.normal[0])};
      for (int k = 0; k < 3; ++k) lo[k] = f.centre[k] - half[k], hi[k] = f.centre[k] + half[k];
      Box* into = nullptr;
      for (Box& b : panels) {
        const double facing = b.p.normal[0] * f.normal[0] + b.p.normal[2] * f.normal[2];
        const double plane = (f.centre[0] - b.p.centre[0]) * f.normal[0] +
                             (f.centre[2] - b.p.centre[2]) * f.normal[2];
        bool near = facing > 0.9 && std::abs(plane) < 0.3;
        for (int k = 0; k < 3 && near; ++k) near = lo[k] < b.hi[k] + 0.5 && hi[k] > b.lo[k] - 0.5;
        if (near) {
          into = &b;
          break;
        }
      }
      if (!into) {
        panels.push_back({f, {lo[0], lo[1], lo[2]}, {hi[0], hi[1], hi[2]}});
        continue;
      }
      for (int k = 0; k < 3; ++k) {
        into->lo[k] = std::min(into->lo[k], lo[k]);
        into->hi[k] = std::max(into->hi[k], hi[k]);
      }
      into->p.area += f.area;
    }
    for (Box& b : panels) {
      Portal& p = b.p;
      for (int k = 0; k < 3; ++k) p.centre[k] = 0.5 * (b.lo[k] + b.hi[k]);
      p.width =
          std::abs(p.normal[2]) * (b.hi[0] - b.lo[0]) + std::abs(p.normal[0]) * (b.hi[2] - b.lo[2]);
      p.height = b.hi[1] - b.lo[1];
      s.portals.push_back(p);
    }
    std::sort(s.portals.begin(), s.portals.end(),
              [](const Portal& a, const Portal& b) { return a.area > b.area; });
  }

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
  place_fires(s);
  seen_lights(s);
  return true;
}

std::vector<std::array<float, 3>> texture_means(const Scene& scene) {
  std::vector<std::array<float, 3>> out(scene.map.textures.size(), {0.5f, 0.5f, 0.5f});
  // A texture's atlas rectangle, from any vertex drawn with it.
  std::vector<int64_t> drawn(scene.map.vertices.size(), -1);
  for (size_t i = 0; i < scene.vertices.size(); ++i) {
    if (scene.vertices[i].source < drawn.size()) drawn[scene.vertices[i].source] = int64_t(i);
  }
  std::vector<bool> done(out.size(), false);
  const Atlas& a = scene.textures;
  if (a.levels.empty()) return out;
  for (const Surface& sf : scene.map.surfaces) {
    if (sf.count == 0 || sf.texture >= out.size() || done[sf.texture]) continue;
    const int64_t di = drawn[scene.map.indices[sf.first]];
    if (di < 0) continue;
    const float* r = scene.vertices[size_t(di)].rect;
    const auto x0 = uint32_t(r[0]), y0 = uint32_t(r[1]), w = uint32_t(r[2]), h = uint32_t(r[3]);
    double sum[3] = {0, 0, 0}, n = 0;
    for (uint32_t y = y0; y < std::min(y0 + h, a.height); ++y)
      for (uint32_t x = x0; x < std::min(x0 + w, a.width); ++x) {
        const uint8_t* t = &a.levels[0][(size_t(y) * a.width + x) * 4];
        for (int k = 0; k < 3; ++k) sum[k] += srgb_decode(t[k]);
        n += 1;
      }
    if (n > 0) {
      for (int k = 0; k < 3; ++k) out[sf.texture][size_t(k)] = float(sum[k] / n);
    }
    done[sf.texture] = true;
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
    const auto [first, count] = scene.face_runs[si];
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
    l.seen = l.flame || l.fire != Fire::none || l.globe;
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
    if (l.physical) continue;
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
