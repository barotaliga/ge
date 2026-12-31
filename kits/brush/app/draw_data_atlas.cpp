// The classic map experiment's data, loading a scene: every texture placed in the atlas with its
// mips, and every face's lightmap in the lightmap atlas.
//
// ge:summary load_scene's atlas stages: textures, mips, lamps and reflections; the lightmap atlas
// ge:keywords lab classic bsp texture-atlas mip lamp reflection shelf-packer lightmap-atlas
// ge:keywords vertex-lit luxel-block
// ge:skill brush labs
#include <algorithm>
#include <array>
#include <bit>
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
#include "brush/app/warp_grid.hpp"
#include "brush/bytes.hpp"
#include "brush/lights.hpp"
#include "brush/read.hpp"
#include "brush/srgb.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"
#include "core/parallel.hpp"
#include "core/side_work.hpp"

namespace ge::brush::app::detail::draw_data {

namespace {

// Mip `out` (tw x th RGBA) of the pw x ph level above it: each texel the mean of its four.
void halve(const std::vector<uint8_t>& above, uint32_t pw, uint32_t ph, std::vector<uint8_t>& out,
           uint32_t tw, uint32_t th) {
  out.resize(size_t(tw) * th * 4);
  if (pw == 2 * tw && ph == 2 * th) {  // every texel's four are its own
    for (uint32_t y = 0; y < th; ++y) {
      const uint8_t* a = &above[size_t(y) * 2 * pw * 4];
      const uint8_t* b = a + size_t(pw) * 4;
      uint8_t* to = &out[size_t(y) * tw * 4];
      for (uint32_t x = 0; x < tw; ++x, a += 8, b += 8, to += 4)
        for (int c = 0; c < 4; ++c) to[c] = uint8_t((a[c] + a[c + 4] + b[c] + b[c + 4]) / 4);
    }
    return;
  }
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

// `from` (w x h RGBA) stretched to tw x th, as the 3D-card renderers stretched a texture their
// cards could not hold: the nearest texel, across from each texel's middle, down from its top.
std::vector<uint8_t> stretched(const std::vector<uint8_t>& from, uint32_t w, uint32_t h,
                               uint32_t tw, uint32_t th) {
  if (w == tw && h == th) return from;
  std::vector<uint8_t> out(size_t(tw) * th * 4);
  const uint32_t step = uint32_t((uint64_t(w) << 16) / tw);  // 16.16 fixed point
  for (uint32_t y = 0; y < th; ++y) {
    const uint8_t* row = &from[size_t(uint64_t(y) * h / th) * w * 4];
    for (uint32_t x = 0; x < tw; ++x)
      std::memcpy(&out[(size_t(y) * tw + x) * 4], row + ((step / 2 + uint64_t(x) * step) >> 16) * 4,
                  4);
  }
  return out;
}

}  // namespace

std::pair<uint32_t, uint32_t> Loading::size_of(size_t i) const {
  const std::vector<Mips>& pics = *mips;
  if (i >= n_tex) {
    const MapPicture& r = *reflections[i - n_tex];
    return std::pair<uint32_t, uint32_t>{r.reflection_width, r.reflection_height};
  }
  if (i < pics.size() && pics[i].width > 0)
    return std::pair<uint32_t, uint32_t>{pics[i].width, pics[i].height};
  if (i < pics.size() && !pics[i].rgba.empty())  // a full-colour picture with no indexed one
    return std::pair<uint32_t, uint32_t>{pics[i].rgba_width, pics[i].rgba_height};
  return std::pair<uint32_t, uint32_t>{16, 16};
}

FaceLight Loading::light_of(const Surface& sf) const {
  return sf.texture < mips->size() ? (*mips)[sf.texture].light : FaceLight::map;
}

bool Loading::by_lightmap(const Surface& sf) const {
  if (sf.lightmap < 0) return false;
  const FaceLight l = light_of(sf);
  return !paged || l == FaceLight::map || l == FaceLight::map_or_full;
}

namespace {

// A cover (a byte a texel, pw x ph) at tw x th, each the mean of the four it stands for.
std::vector<uint8_t> halved_cover(const std::vector<uint8_t>& from, uint32_t pw, uint32_t ph,
                                  uint32_t tw, uint32_t th) {
  std::vector<uint8_t> to(size_t(tw) * th, 0);
  for (uint32_t y = 0; y < th; ++y)
    for (uint32_t x = 0; x < tw; ++x) {
      uint32_t sum = 0;
      for (uint32_t dy = 0; dy < 2; ++dy)
        for (uint32_t dx = 0; dx < 2; ++dx)
          sum += from[size_t(std::min(y * 2 + dy, ph - 1)) * pw + std::min(x * 2 + dx, pw - 1)];
      to[size_t(y) * tw + x] = uint8_t((sum + 2) / 4);
    }
  return to;
}

}  // namespace

void place_textures(Loading& L, std::span<const uint8_t> file, std::span<const uint8_t> palette) {
  Scene& s = L.s;
  const Map& m = L.m;
  const TextureSource& source = L.source;
  // ── The texture atlas: every texture at its rectangle, rounded so each mip halves it ──
  // A source may hand a texture larger than the map's (2, 4 or 8 times across: an upscaled copy);
  // its rectangle is that much larger and its faces' texture coordinates scaled to match. The
  // frames of an animated sequence keep one scale, or all fall back to the map's own.
  // The pictures: the game's own reader's (`TextureSource::pictures`), else what the file carries
  // (only 29 and BSP2 do; another family's come from the source or are checks).
  if (source.pictures == nullptr && (m.family == Family::v29 || m.family == Family::bsp2))
    L.read = read_map_pictures(file);
  L.mips = source.pictures != nullptr ? source.pictures : &L.read;
  const std::vector<Mips>& mips = *L.mips;
  L.anims = build_texture_anims(m);
  const TextureAnims& anims = L.anims;
  // The pictures the faces' reflections are laid from (MapPicture::reflection), each once, placed
  // in the atlas after the map's textures.
  L.n_tex = m.textures.size();
  const size_t n_tex = L.n_tex;
  std::vector<const MapPicture*>& reflections = L.reflections;
  std::vector<uint32_t>& reflection_of = L.reflection_of;
  reflection_of.assign(n_tex, UINT32_MAX);
  for (size_t i = 0; i < n_tex && i < mips.size(); ++i) {
    const MapPicture& p = mips[i];
    const bool shines = p.shine.size() == size_t(p.rgba_width) * p.rgba_height;
    if (p.reflection.empty() || (!shines && !p.reflection_blends) ||
        p.reflection.size() != size_t(p.reflection_width) * p.reflection_height * 4)
      continue;
    const auto same =
        std::find_if(reflections.begin(), reflections.end(),
                     [&](const MapPicture* r) { return r->reflection_name == p.reflection_name; });
    reflection_of[i] = uint32_t(same - reflections.begin());
    if (same == reflections.end()) reflections.push_back(&p);
  }
  const size_t entries = n_tex + reflections.size();
  std::vector<Placed>& placed = L.placed;
  placed.assign(entries, Placed{});
  std::vector<uint32_t>& scale_of = L.scale_of;
  scale_of.assign(entries, 1);
  std::vector<std::vector<uint8_t>> own(entries);
  std::vector<std::vector<uint8_t>> own_surface(entries);  // MapPicture::maps' relief
  // The name a texture's relief is asked of the source by (TextureSource::surface), once it is
  // laid: held with every other picture it is as much again as all the colours. Empty: none.
  std::vector<std::string_view> relief_of(entries);
  for (size_t i = 0; i < m.textures.size(); ++i) {
    if (s.sky_texture == UINT32_MAX && m.textures[i].sky) s.sky_texture = uint32_t(i);
  }
  // The game's own full-colour pictures first (they win over the source's): each at the map's
  // size times the least of 1, 2, 4 or 8 that holds it (8 at most), read at each texel's centre,
  // its colour into the atlas (glowing where the picture marks it: `MapPicture::glow`) and its
  // alpha into the cover.
  std::vector<std::vector<uint8_t>> own_cover(entries);
  std::vector<bool>& shines_of = L.shines_of;  // its alpha is MapPicture::shine's
  shines_of.assign(n_tex, false);
  for (size_t r = 0; r < reflections.size(); ++r) {
    own[n_tex + r] = reflections[r]->reflection;
    brighten_picture(own[n_tex + r], source.picture_gamma);
    if (reflections[r]->reflection_blends) continue;  // its alpha is how it blends
    for (size_t at = 3; at < own[n_tex + r].size(); at += 4) own[n_tex + r][at] = 0;  // no glow
  }
  // Each texture alone, side by side: the pictures' sizes and what a source reads for each differ
  // by much, so each is a piece of its own, the largest first (one begun last is waited for alone).
  std::vector<uint8_t> shines(n_tex, 0);
  const auto own_one = [&](size_t i) {
    const MapPicture& p = mips[i];
    if (p.rgba.empty() || p.rgba_width == 0 || p.rgba_height == 0 ||
        p.rgba.size() != size_t(p.rgba_width) * p.rgba_height * 4)
      return;
    const auto [w, h] = L.size_of(i);
    // An enhanced copy of the picture's own file (TextureSource::replace, by `MapPicture::file`,
    // 1, 2, 4 or 8 times its size): its colour from there, its cut, glow and shine the picture's.
    std::vector<uint8_t> up;
    uint32_t uk = 0;
    if (source.replace && !p.file.empty() &&
        source.replace(source.user, p.file, p.rgba_width, p.rgba_height, {}, palette, &up)) {
      for (uint32_t k : {1u, 2u, 4u, 8u})
        if (up.size() == size_t(p.rgba_width) * k * p.rgba_height * k * 4) uk = k;
    }
    const uint32_t cw = p.rgba_width * (uk == 0 ? 1 : uk), ch = p.rgba_height * (uk == 0 ? 1 : uk);
    const uint8_t* colour = uk == 0 ? p.rgba.data() : up.data();
    uint32_t k = 1;
    while (k < 8 && (w * k < cw || h * k < ch)) k *= 2;
    const uint32_t tw = w * k, th = h * k;
    std::vector<uint8_t> rgba(size_t(tw) * th * 4), cover(size_t(tw) * th);
    const bool lights = p.glow.size() == size_t(p.rgba_width) * p.rgba_height;  // its glow marks
    const bool shine = !lights && p.shine.size() == size_t(p.rgba_width) * p.rgba_height;
    shines[i] = shine ? 1 : 0;
    for (uint32_t y = 0; y < th; ++y) {
      const uint32_t sy = uint32_t((uint64_t(y) * 2 + 1) * p.rgba_height / (uint64_t(th) * 2));
      for (uint32_t x = 0; x < tw; ++x) {
        const uint32_t sx = uint32_t((uint64_t(x) * 2 + 1) * p.rgba_width / (uint64_t(tw) * 2));
        const uint8_t* src = &p.rgba[(size_t(sy) * p.rgba_width + sx) * 4];
        const uint32_t cy = uint32_t((uint64_t(y) * 2 + 1) * ch / (uint64_t(th) * 2));
        const uint32_t cx = uint32_t((uint64_t(x) * 2 + 1) * cw / (uint64_t(tw) * 2));
        const uint8_t* col = &colour[(size_t(cy) * cw + cx) * 4];
        uint8_t* dst = &rgba[(size_t(y) * tw + x) * 4];
        dst[0] = col[0], dst[1] = col[1], dst[2] = col[2];
        dst[3] = shine ? p.shine[size_t(sy) * p.rgba_width + sx]
                 : lights && p.glow[size_t(sy) * p.rgba_width + sx] > 127 ? 255
                                                                          : 0;
        cover[size_t(y) * tw + x] = src[3];
      }
    }
    brighten_picture(rgba, source.picture_gamma);
    own[i] = std::move(rgba);
    own_cover[i] = std::move(cover);
    scale_of[i] = k;
    // The enhanced copy's relief beside it, when it is the size the picture is laid at.
    if (uk != 0 && source.surface) relief_of[i] = p.file;
  };
  const size_t owned = std::min(m.textures.size(), mips.size());
  s.both_sides.clear();
  for (size_t i = 0; i < owned; ++i) {
    if (!mips[i].both_sides) continue;
    s.both_sides.resize(m.textures.size(), 0);
    s.both_sides[i] = 1;
  }
  std::vector<size_t> largest(owned);
  std::iota(largest.begin(), largest.end(), size_t{0});
  std::stable_sort(largest.begin(), largest.end(), [&](size_t a, size_t b) {
    const auto [aw, ah] = L.size_of(a);
    const auto [bw, bh] = L.size_of(b);
    return size_t(aw) * ah > size_t(bw) * bh;
  });
  ge::core::parallel_bands(owned, owned, [&](size_t begin, size_t end) {
    for (size_t n = begin; n < end; ++n) own_one(largest[n]);
  });
  for (size_t i = 0; i < owned; ++i) shines_of[i] = shines[i] != 0;
  const auto replace_one = [&](size_t i) {
    if (!mips[i].level[0] || !own[i].empty()) return;
    // The sky and the liquids are left to the pack whatever their names: the map says which they
    // are (29 by a name's mark, 38 by its flags), and the renderers draw them their own way.
    if (m.textures[i].sky || m.textures[i].liquid != Liquid::none) return;
    const auto [w, h] = L.size_of(i);
    std::vector<uint8_t> rgba;
    if (!source.replace(source.user, m.textures[i].name, w, h, {mips[i].level[0], size_t(w) * h},
                        palette, &rgba))
      return;
    for (uint32_t k : {1u, 2u, 4u, 8u}) {
      if (rgba.size() == size_t(w) * k * h * k * 4) {
        own[i] = std::move(rgba);
        scale_of[i] = k;
        break;
      }
    }
    // Its relief, at the picture's size.
    if (!own[i].empty() && source.surface) relief_of[i] = m.textures[i].name;
  };
  // The source's relief of a texture laid w x h texels; empty when it has none of that size.
  const auto read_relief = [&](size_t i, uint32_t w, uint32_t h) {
    std::vector<uint8_t> relief;
    if (relief_of[i].empty() || !source.surface(source.user, relief_of[i], w, h, &relief) ||
        relief.size() != size_t(w) * h * 4)
      relief.clear();
    relief_of[i] = {};
    return relief;
  };
  // The maps the picture's maker gave with it (MapPicture::maps), over what it has by now; where it
  // is still the map file's own, that at the size they need. Not the sky's or a liquid's.
  const auto dress_one = [&](size_t i) {
    const SurfaceMaps& maps = mips[i].maps;
    if (!maps.any() || shines_of[i] || m.textures[i].sky || m.textures[i].liquid != Liquid::none)
      return;
    const auto [w, h] = L.size_of(i);
    if (own[i].empty()) {
      if (!mips[i].level[0]) return;
      const uint32_t across = std::max(maps.width, maps.glow_width);
      uint32_t k = 1;
      while (k < 8 && w * k < across) k *= 2;
      const bool glows = m.family == Family::v29 || m.family == Family::bsp2;
      own[i].resize(size_t(w) * k * h * k * 4);
      for (size_t at = 0; at < own[i].size() / 4; ++at) {
        const uint8_t idx =
            mips[i].level[0][at / (size_t(w) * k) / k * w + at % (size_t(w) * k) / k];
        std::copy_n(&palette[size_t(idx) * 3], 3, &own[i][at * 4]);
        own[i][at * 4 + 3] = glows && idx >= 224 && idx != 255 ? 255 : 0;
      }
      scale_of[i] = k;
    }
    if (own_surface[i].empty()) own_surface[i] = read_relief(i, w * scale_of[i], h * scale_of[i]);
    lay_surface_maps(maps, w * scale_of[i], h * scale_of[i], own[i], own_surface[i]);
  };
  if (source.replace) core::run_pieces(owned, {}, {}, [&](size_t n) { replace_one(largest[n]); });
  core::run_pieces(owned, {}, {}, [&](size_t n) { dress_one(largest[n]); });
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
        relief_of[i] = {};
        shines_of[i] = false;
        own_cover[i].clear();
        scale_of[i] = 1;
      }
    }
  }
  // ONLY AS MUCH AS THERE IS ROOM FOR: while the textures ask more than the atlas may hold
  // (`TextureSource::most_texels`, and what a GPU takes), those the most times the map's size are
  // halved, all of them, so a map's walls stay alike and none is left the pack's among finer ones.
  std::vector<uint8_t> cuts(entries, 0);  // how often each was
  {
    constexpr uint64_t kMostTexels = uint64_t(kMostSide) * kMostSide / 8 * 7;  // some lies unused
    const uint64_t most =
        source.most_texels == 0 ? kMostTexels : std::min(kMostTexels, source.most_texels);
    for (;;) {
      uint64_t asked = 0;
      uint32_t top = 1;
      for (size_t i = 0; i < entries; ++i) {
        const auto [w, h] = L.size_of(i);
        asked += uint64_t(w) * h * scale_of[i] * scale_of[i];
        top = std::max(top, scale_of[i]);
      }
      if (asked <= most || top == 1) break;
      core::run_pieces(entries, {}, {}, [&](size_t i) {
        if (scale_of[i] != top) return;
        const auto [w, h] = L.size_of(i);
        const uint32_t pw = w * top, ph = h * top, tw = pw / 2, th = ph / 2;
        std::vector<uint8_t> here;
        for (std::vector<uint8_t>* p : {&own[i], &own_surface[i]}) {
          if (p->empty()) continue;
          halve(*p, pw, ph, here, tw, th);
          std::vector<uint8_t>(here).swap(*p);
        }
        if (!own_cover[i].empty()) own_cover[i] = halved_cover(own_cover[i], pw, ph, tw, th);
        scale_of[i] = top / 2;
        ++cuts[i];
      });
    }
  }
  const bool scaled =
      std::any_of(scale_of.begin(), scale_of.end(), [](uint32_t k) { return k > 1; });
  // Two more under the four the map carries: an upscaled copy's, or the 3D card's, which held
  // every level (a long wall's far end is drawn from its fifth).
  s.textures.mips = scaled || (source.box_gamma > 0 && source.box_stretch) ? 6 : 4;
  const uint32_t align = 1u << (s.textures.mips - 1);
  // A texture's place in the 3D-card renderers' copy, which its place in the atlas has room for.
  const bool stretch = source.box_gamma > 0 && source.box_stretch;
  const auto card = [&](const Placed& p) {
    Placed held = p;
    if (stretch) held.w = std::bit_ceil(p.w), held.h = std::bit_ceil(p.h);
    return held;
  };
  {
    std::vector<size_t> order(entries);
    std::iota(order.begin(), order.end(), size_t{0});
    for (size_t i = 0; i < entries; ++i) {
      const auto [w, h] = L.size_of(i);
      placed[i].w = w * scale_of[i];
      placed[i].h = h * scale_of[i];
    }
    std::sort(order.begin(), order.end(),
              [&](size_t a, size_t b) { return card(placed[a]).h > card(placed[b]).h; });
    // The narrowest atlas, 2048 texels and up, whose height stays in a GPU's limits.
    uint32_t width = 2048;
    for (;; width *= 2) {
      Shelf shelf(width);
      for (size_t i : order) {
        const Placed room = card(placed[i]);
        shelf.place(up_to(room.w, align), up_to(room.h, align), &placed[i].x, &placed[i].y);
      }
      s.textures.height = up_to(std::max(shelf.height(), align), align);
      if (s.textures.height <= kMostSide || width >= kMostSide) break;
    }
    s.textures.width = width;
    for (const uint32_t k : scale_of)
      s.textures.finer = std::max(s.textures.finer, uint32_t(std::bit_width(k)) - 1);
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
        const auto [w, h] = L.size_of(i);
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
    // Each texture's levels alone, side by side.
    const auto levels_of = [&](size_t i) {
      const Placed& p = placed[i];
      const bool replaced = !own[i].empty();
      if (replaced) rgba[i][0] = std::move(own[i]);
      for (uint32_t k = replaced ? 1 : 0; k < levels; ++k) {
        const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
        if (replaced || k >= 4 || (p.w >> k) == 0 || (p.h >> k) == 0) {
          halve(rgba[i][k - 1], std::max(p.w >> (k - 1), 1u), std::max(p.h >> (k - 1), 1u),
                rgba[i][k], tw, th);
          continue;
        }
        rgba[i][k].assign(size_t(tw) * th * 4, 0);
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
    };
    ge::core::parallel_bands(placed.size(), [&](size_t begin, size_t end) {
      for (size_t i = begin; i < end; ++i) levels_of(i);
    });
    // A picture its material made says itself what glows (`MapPicture::glow`, or a stage played
    // over it): by its brightness alone a pale trim beside a small lamp glowed too.
    for (size_t i = 0; i < n_tex && source.lamps; ++i)
      if (m.textures[i].lamp > 0 && !m.textures[i].sky &&
          !(i < mips.size() && (!mips[i].rgba.empty() || !mips[i].maps.glow.empty())))
        mark_lamp(rgba[i]);
    if (s.sky_texture < placed.size() && !rgba[s.sky_texture][0].empty())
      s.sky_colours =
          sky_colours_of(rgba[s.sky_texture][0], placed[s.sky_texture].w, placed[s.sky_texture].h);
    // The textures a second time as a 3D-card renderer uploaded them (TextureSource::box_gamma):
    // level 0 through the gamma, each level under it the mean of the four texels above.
    const bool boxed = source.box_gamma > 0 && s.textures.height * 2 <= kMostSide;
    std::vector<std::vector<std::vector<uint8_t>>> box(boxed ? placed.size() : 0,
                                                       std::vector<std::vector<uint8_t>>(levels));
    if (boxed) {
      uint8_t ramp[256];
      for (int c = 0; c < 256; ++c)
        ramp[c] = uint8_t(std::clamp(
            std::floor(std::pow((c + 1) / 256.0, source.box_gamma) * 255.0 + 0.5), 0.0, 255.0));
      const auto box_of = [&](size_t i) {
        const Placed p = card(placed[i]);
        box[i][0] = stretched(rgba[i][0], placed[i].w, placed[i].h, p.w, p.h);
        for (size_t at = 0; at < box[i][0].size(); ++at)
          if (at % 4 != 3) box[i][0][at] = ramp[box[i][0][at]];
        for (uint32_t k = 1; k < levels; ++k) {
          const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
          halve(box[i][k - 1], std::max(p.w >> (k - 1), 1u), std::max(p.h >> (k - 1), 1u),
                box[i][k], tw, th);
          // the marks a texel's alpha carries stay the level's own
          const std::vector<uint8_t> own_marks = stretched(
              rgba[i][k], std::max(placed[i].w >> k, 1u), std::max(placed[i].h >> k, 1u), tw, th);
          for (size_t at = 3; at < box[i][k].size(); at += 4) box[i][k][at] = own_marks[at];
        }
      };
      ge::core::parallel_bands(placed.size(), [&](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) box_of(i);
      });
      s.box_row = s.textures.height;
      s.box_stretched = stretch;
      s.textures.height *= 2;
    }
    // An atlas's levels made, tens of megabytes each, then the textures laid in them, each its own
    // rectangle: both side by side. The colours first and their own pictures let go, then the
    // relief, each read as it is laid: upscaled, one atlas is hundreds of megabytes.
    const auto make_levels = [&](Atlas& atlas, const uint8_t* texel) {
      atlas.width = s.textures.width;
      atlas.height = s.textures.height;
      atlas.mips = levels;
      atlas.levels.resize(levels);
      std::vector<TexelFill> fills;
      for (uint32_t k = 0; k < levels; ++k) {
        fills.push_back({&atlas.levels[k], size_t(atlas.width >> k) * (atlas.height >> k) * 4});
        if (texel != nullptr) std::memcpy(fills.back().texel, texel, 4);
      }
      fill_texels(fills);
    };
    make_levels(s.textures, nullptr);
    // `texels` (tw x th) into level `k` of `atlas`, at `p` moved down `row` texels.
    const auto lay = [&](Atlas& atlas, uint32_t k, const Placed& p, uint32_t row, uint32_t tw,
                         uint32_t th, const std::vector<uint8_t>& texels) {
      Texels& level = atlas.levels[k];
      const uint32_t w = atlas.width >> k;
      for (uint32_t y = 0; y < th; ++y)
        std::memcpy(&level[((size_t(((p.y + row) >> k) + y) * w) + (p.x >> k)) * 4],
                    &texels[size_t(y) * tw * 4], size_t(tw) * 4);
    };
    ge::core::parallel_bands(placed.size(), placed.size(), [&](size_t begin, size_t end) {
      for (size_t i = begin; i < end; ++i) {
        const Placed& p = placed[i];
        for (uint32_t k = 0; k < levels; ++k) {
          lay(s.textures, k, p, 0, std::max(p.w >> k, 1u), std::max(p.h >> k, 1u), rgba[i][k]);
          if (!boxed) continue;
          const Placed held = card(p);
          lay(s.textures, k, held, s.box_row, std::max(held.w >> k, 1u), std::max(held.h >> k, 1u),
              box[i][k]);
        }
        rgba[i] = {};
        if (boxed) box[i] = {};
      }
    });
    // The relief of texture `i`, its mips each halved from the one above; false when it has none.
    // The atlas is made for the first that has: flat where a texture has no relief.
    const auto relief_laid = [&](size_t i) {
      const Placed& p = placed[i];
      std::vector<uint8_t> above = std::move(own_surface[i]), here;
      if (above.empty()) {
        above = read_relief(i, p.w << cuts[i], p.h << cuts[i]);
        for (uint32_t cut = cuts[i]; cut > 0 && !above.empty(); --cut) {
          halve(above, p.w << cut, p.h << cut, here, p.w << (cut - 1), p.h << (cut - 1));
          above.swap(here);
        }
      }
      if (above.empty()) return false;
      if (s.surface.levels.empty()) make_levels(s.surface, kFlatSurface);
      for (uint32_t k = 0; k < levels; ++k) {
        const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
        if (k > 0) {
          halve(above, std::max(p.w >> (k - 1), 1u), std::max(p.h >> (k - 1), 1u), here, tw, th);
          above.swap(here);
        }
        lay(s.surface, k, p, 0, tw, th, above);
      }
      return true;
    };
    // One after another until the atlas stands, then side by side.
    size_t after = 0;
    while (after < placed.size() && !relief_laid(after)) ++after;
    if (++after < placed.size()) {
      const size_t left = placed.size() - after;
      ge::core::parallel_bands(left, left, [&](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) relief_laid(after + i);
      });
    }
    if (indexed) {
      s.palette_indices.width = s.textures.width;
      s.palette_indices.height = s.textures.height;
      s.palette_indices.mips = levels;
      for (uint32_t k = 0; k < levels; ++k) {
        const uint32_t w = s.textures.width >> k, h = s.textures.height >> k;
        Texels level(size_t(w) * h, uint8_t{0});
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
        s.cover.levels.emplace_back(size_t(s.cover.width >> k) * (s.cover.height >> k),
                                    uint8_t(255));
      for (size_t i = 0; i < placed.size(); ++i) {
        if (cover0[i].empty()) continue;
        const Placed& p = placed[i];
        std::vector<uint8_t> above = std::move(cover0[i]);
        for (uint32_t k = 0; k < levels; ++k) {
          const uint32_t tw = std::max(p.w >> k, 1u), th = std::max(p.h >> k, 1u);
          if (k > 0) {
            const uint32_t pw = std::max(p.w >> (k - 1), 1u), ph = std::max(p.h >> (k - 1), 1u);
            above = halved_cover(above, pw, ph, tw, th);
          }
          Texels& level = s.cover.levels[k];
          const uint32_t w = s.cover.width >> k;
          for (uint32_t y = 0; y < th; ++y)
            std::memcpy(&level[(size_t((p.y >> k) + y) * w) + (p.x >> k)], &above[size_t(y) * tw],
                        tw);
        }
      }
    }
  }
}

void place_lightmaps(Loading& L) {
  Scene& s = L.s;
  const Map& m = L.m;
  const TextureSource& source = L.source;
  // ── The lightmap atlas: each face's styles, a layer each, with a luxel's border ──
  std::vector<LmPlace>& lm_at = L.lm_at;
  lm_at.assign(m.lightmaps.size(), LmPlace{});
  // A 46 MAP'S LIGHT. Its lightmaps are pages many faces share, one style each, and its stored
  // light is lifted as its game shows it (`TextureSource::light_lift`). A face lit by its
  // vertices' colours (its picture's `FaceLight`, or a face with no lightmap) gets luxels of its
  // own: a block of kBlock x kBlock a triangle, the three colours at the middle four's corners
  // and the plane through them carried to the rim, so the atlas's filter gives the triangle the
  // same blend of its corners a vertex colour would.
  L.paged = m.family == Family::v46;
  const bool paged = L.paged;
  const auto by_vertices = [&](const Surface& sf) {
    if (!paged || m.vertex_rgba.size() < m.vertices.size() * 4 || sf.count == 0) return false;
    if (sf.kind == SurfaceKind::sky || sf.kind == SurfaceKind::liquid) return false;
    if (m.textures[sf.texture].portal) return false;  // a teleporter's field is its own light
    const FaceLight l = L.light_of(sf);
    return l == FaceLight::vertices || (l == FaceLight::map && sf.lightmap < 0);
  };
  std::vector<uint32_t>& first_block = L.first_block;  // of a face lit by vertices
  first_block.assign(m.surfaces.size(), UINT32_MAX);
  std::vector<LmPlace>& strips = L.strips;  // kStrip blocks each
  {
    uint32_t blocks = 0;
    for (size_t si = 0; si < m.surfaces.size(); ++si) {
      if (!by_vertices(m.surfaces[si])) continue;
      first_block[si] = blocks;
      blocks += m.surfaces[si].count / 3;
    }
    strips.resize((blocks + kStrip - 1) / kStrip);
    s.light_layers = 1;
    for (const Surface& sf : m.surfaces) {
      if (sf.lightmap >= 0) s.light_layers = std::max<uint32_t>(s.light_layers, sf.styles);
    }
    // As narrow as a strip where that fits (the layers stand on each other, so a large map with
    // flickering lamps is four times as tall as its faces ask), and wider where it does not.
    uint32_t layer = 0;
    for (uint32_t width = kStrip * kBlock;; width *= 2) {
      Shelf shelf(width);
      for (size_t i = 0; i < m.lightmaps.size(); ++i) {
        shelf.place(m.lightmaps[i].width + 2, m.lightmaps[i].height + 2, &lm_at[i].x, &lm_at[i].y);
      }
      for (LmPlace& strip : strips) shelf.place(kStrip * kBlock, kBlock, &strip.x, &strip.y);
      layer = std::max(shelf.height(), 4u);
      s.light.width = width;
      s.light.height = layer * s.light_layers;
      if (s.light.height <= kMostSide || width >= kMostSide) break;
    }
    Texels level(size_t(s.light.width) * s.light.height * 4, uint8_t{0});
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
}

}  // namespace ge::brush::app::detail::draw_data
