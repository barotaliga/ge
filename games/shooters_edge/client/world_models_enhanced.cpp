// The enhanced skins of the window's models (r_models_upscale): each one's copies unpacked from the
// cache of the game its file came from while the rest of the world is read, then worn at the
// largest scale the skins' atlas has room for.
//
// - a paletted game's model: models/<name>/skin<k>.png;
// - a model painted with a full-colour picture: that picture's own copy;
// - A BRUSH ITEM (a health box, an ammo crate, small maps of their own): its skin painted again
//   from its map's textures' enhanced copies, with their relief as the skin's material, so its
//   planks and labels are lit as the walls are (r_relief): by the lights alone, since the room's
//   even reflection greys paint this dark (`MorphSkin::reflects`).
//
// ge:summary The window's models' enhanced skins: boxes and other games' items too, unpacked, worn
// ge:keywords world-models enhance-skin cached_skins upscaled skin health-box ammo-box brush-item
// ge:keywords r_models_upscale start_cache_skins wear_cache_skins remix other-game relief atlas
// ge:skill render shooter classicenhance
// ge:test tests/shooters_edge_classic_models_test.cpp
#include "shooters_edge/client/world_models_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <future>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/output.hpp"
#include "core/side_work.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"

namespace shooters_edge::client {

using namespace detail::world_models;

namespace {

// How many times the pack's skin `skin` the enhanced copy `big` is across and down; 0 when it is
// not a whole multiple of 2 or more.
uint32_t scale_of(const gr::MorphSkin& skin, const ge::assets::Image& big) {
  if (skin.width == 0 || skin.height == 0 || big.width <= 0 || big.height <= 0) return 0;
  const uint32_t w = uint32_t(big.width), h = uint32_t(big.height);
  const uint32_t k = w / skin.width;
  if (k < 2 || w != skin.width * k || h != skin.height * k || big.rgba.size() != size_t(w) * h * 4)
    return 0;
  return k;
}

// `skin` (the pack's own) redrawn from its enhanced copy `big` (`from` times its size) at `k`
// times its size, each texel the mean of the copy's under it: the colours the copy's, each
// texel's mark its source texel's.
void enhance_skin(gr::MorphSkin& skin, const ge::assets::Image& big, uint32_t from, uint32_t k) {
  const uint32_t w = skin.width * k, h = skin.height * k, step = from / k;
  if (step == 0) return;
  std::vector<uint8_t> rgba;
  if (step == 1) {
    rgba = big.rgba;
  } else {
    // Each texel the mean of its step x step: a row of them summed, then divided.
    rgba.resize(size_t(w) * h * 4);
    std::vector<uint32_t> sums(size_t(w) * 4);
    for (uint32_t y = 0; y < h; y++) {
      std::fill(sums.begin(), sums.end(), 0u);
      for (uint32_t j = 0; j < step; j++) {
        const uint8_t* in = &big.rgba[(size_t(y) * step + j) * size_t(big.width) * 4];
        for (size_t x = 0; x < w; x++)
          for (uint32_t i = 0; i < step; i++, in += 4)
            for (size_t c = 0; c < 4; c++) sums[x * 4 + c] += in[c];
      }
      uint8_t* out = &rgba[size_t(y) * w * 4];
      for (size_t n = 0; n < sums.size(); n++) out[n] = uint8_t(sums[n] / (step * step));
    }
  }
  std::vector<uint8_t> marks;
  if (!skin.marks.empty()) {
    marks.resize(size_t(w) * h);
    for (uint32_t y = 0; y < h; y++)
      for (uint32_t x = 0; x < w; x++)
        marks[size_t(y) * w + x] = skin.marks[size_t(y / k) * skin.width + x / k];
  }
  skin.width = w;
  skin.height = h;
  skin.rgba = std::move(rgba);
  skin.marks = std::move(marks);
}

std::string key_of(const CacheSkins& c) {
  return c.cache.string() + "|" + c.stem + c.picture + "@" + std::to_string(c.width) + "x" +
         std::to_string(c.height);
}

// `c`'s copies read from its cache; null when it has none.
std::shared_ptr<const CachedSkins> unpack(const CacheSkins& c) {
  CachedSkins out;
  if (!c.box.faces.empty()) {
    models::BrushSkinMaps maps;
    const auto read = [&c](const std::string& name, uint32_t w, uint32_t h,
                           std::vector<uint8_t>* colour, std::vector<uint8_t>* relief) {
      if (!ge::classic::cached_texture(c.cache, name, w, h, colour)) return false;
      uint32_t k = 1;
      while (size_t(w) * h * (k + 1) * (k + 1) * 4 <= colour->size()) k++;
      ge::classic::cached_surface(c.cache, name, w * k, h * k, relief);
      return true;
    };
    if (!models::enhanced_brush_skin(c.box, read, &maps)) return nullptr;
    out.skins.push_back(std::move(maps.colour));
    out.normal = std::move(maps.normal);
    out.surface = std::move(maps.surface);
  } else if (!c.picture.empty()) {
    out.skins.resize(1);
    if (ge::classic::cached_skin(c.cache, c.picture, c.width, c.height, out.skins.data()) == 0)
      return nullptr;
  } else if (!ge::classic::cached_skins(c.cache, c.stem, c.width, c.height, &out.skins)) {
    return nullptr;
  }
  return std::make_shared<const CachedSkins>(std::move(out));
}

// The caches the skins came from, for the console.
std::string from_caches(const std::vector<CacheSkins>& list) {
  std::set<std::string> dirs;
  for (const CacheSkins& c : list)
    if (c.big != nullptr) dirs.insert(c.cache.string());
  std::string out;
  for (const std::string& d : dirs) out += (out.empty() ? "" : " and ") + d;
  return out;
}

// Waits for them, and keeps them in the memo.
void finish_cache_skins(SkinsAhead& a) {
  GE_ZONE("load.models.cache");
  if (a.unpacked.valid()) a.unpacked.get();
  if (a.memo != nullptr)
    for (const size_t i : a.ask)
      if (a.list[i].big != nullptr) a.memo->enhanced.emplace(key_of(a.list[i]), a.list[i].big);
  for (size_t i = 0; i < a.list.size(); i++)
    if (const size_t from = a.held.at(key_of(a.list[i])); from != i)
      a.list[i].big = a.list[from].big;
}

}  // namespace

namespace detail::world_models {

std::shared_ptr<SkinsAhead> start_cache_skins(ModelMemo* memo, std::vector<CacheSkins> list) {
  if (list.empty()) return nullptr;
  auto a = std::make_shared<SkinsAhead>();
  a->memo = memo;
  a->list = std::move(list);
  for (size_t i = 0; i < a->list.size(); i++) {
    const std::string key = key_of(a->list[i]);
    if (!a->held.emplace(key, i).second) continue;
    if (a->memo != nullptr)
      if (const auto it = a->memo->enhanced.find(key); it != a->memo->enhanced.end()) {
        a->list[i].big = it->second;
        continue;
      }
    a->ask.push_back(i);
  }
  if (!a->ask.empty())
    a->unpacked = std::async(std::launch::async, [at = a.get()] {
      ge::core::run_pieces(at->ask.size(), {}, {}, [&](size_t n) {
        CacheSkins& c = at->list[at->ask[n]];
        c.big = unpack(c);
      });
    });
  return a;
}

void wear_cache_skins(SkinsAhead& a, std::vector<gr::MorphModel>& morphs) {
  // The skins with enhanced copies: the morph model, the copy and its scale.
  struct Enhanced {
    size_t at;
    const ge::assets::Image* big;
    uint32_t from;
    const CachedSkins* whole;
  };
  std::vector<Enhanced> enhanced;
  uint32_t most = 0;
  finish_cache_skins(a);
  // The cache's copies of the skins, in the list's order.
  for (const CacheSkins& c : a.list) {
    if (c.big == nullptr || c.big->skins.size() != c.skins) continue;
    for (size_t s = 0; s < c.skins; s++) {
      const uint32_t from = scale_of(morphs[c.first + s].skin, c.big->skins[s]);
      if (from == 0) continue;
      most = std::max(most, from);
      enhanced.push_back({c.first + s, &c.big->skins[s], from, c.big.get()});
    }
  }
  if (enhanced.empty()) return;
  GE_ZONE("load.models.enhance");
  // After the figures, so the enhanced skins take only the room they leave (taken first, they
  // filled the atlas and every figure fell back to the default one). The atlas is one square:
  // every skin raised to twice the pack's first, then each again toward the cache's scale, a
  // step kept only while the atlas still holds them all; the rest stay where they were (the
  // pack's own at worst). Settled by the sizes alone, then each redrawn once, at its last one.
  std::vector<gr::AtlasRect> rects;
  std::vector<uint32_t> at_scale(enhanced.size(), 1);
  std::vector<std::pair<uint32_t, uint32_t>> own;  // the pack's own sizes
  own.reserve(enhanced.size());
  for (const Enhanced& e : enhanced)
    own.emplace_back(morphs[e.at].skin.width, morphs[e.at].skin.height);
  const auto size_to = [&](size_t i, uint32_t k) {
    gr::MorphSkin& skin = morphs[enhanced[i].at].skin;
    skin.width = own[i].first * k;
    skin.height = own[i].second * k;
  };
  for (uint32_t k = 2; k <= most; k *= 2) {
    for (size_t i = 0; i < enhanced.size(); i++) {
      if (at_scale[i] != k / 2 || enhanced[i].from % k != 0) continue;
      size_to(i, k);
      if (gr::pack_morph_atlas(morphs, rects))
        at_scale[i] = k;
      else
        size_to(i, at_scale[i]);
    }
  }
  for (size_t i = 0; i < enhanced.size(); i++) size_to(i, 1);
  ge::core::run_pieces(enhanced.size(), {}, {}, [&](size_t i) {
    const Enhanced& e = enhanced[i];
    if (at_scale[i] < 2) return;
    gr::MorphSkin& skin = morphs[e.at].skin;
    enhance_skin(skin, *e.big, e.from, at_scale[i]);
    skin.normal = e.whole->normal;
    skin.surface = e.whole->surface;
    if (skin.has_material()) skin.reflects = 0;
  });
  size_t kept = 0;
  for (const uint32_t k : at_scale) kept += k > 1;
  ge::core::output::status("shooters_edge: " + std::to_string(kept) + " of " +
                           std::to_string(enhanced.size()) + " skins enhanced from " +
                           from_caches(a.list));
}

void wear_own_maps(gr::MorphSkin& skin, const br::SurfaceMaps& maps) {
  const auto picture = [](uint32_t w, uint32_t h) {
    return ge::assets::Image{int(w), int(h), std::vector<uint8_t>(size_t(w) * h * 4, 255)};
  };
  if (maps.relief()) {
    skin.normal = picture(maps.width, maps.height);
    skin.surface = picture(maps.width, maps.height);
    for (size_t i = 0; i < maps.rgba.size(); i += 4) {
      const float x = float(maps.rgba[i]) / 127.5f - 1, y = float(maps.rgba[i + 1]) / 127.5f - 1;
      const float z = std::sqrt(std::max(0.0f, 1 - x * x - y * y));
      skin.normal.rgba[i] = maps.rgba[i];
      skin.normal.rgba[i + 1] = maps.rgba[i + 1];
      skin.normal.rgba[i + 2] = uint8_t(127.5f + 127.5f * z);
      skin.surface.rgba[i + 1] = maps.rgba[i + 3];
      skin.surface.rgba[i + 2] = 0;  // no metal
    }
  }
  if (!maps.glow.empty()) {
    skin.emissive = picture(maps.glow_width, maps.glow_height);
    skin.emissive.rgba = maps.glow;
    if (!skin.has_material()) {
      skin.surface = picture(1, 1);
      skin.surface.rgba[1] = 191, skin.surface.rgba[2] = 0;
    }
  }
  skin.reflects = 0;
}

}  // namespace detail::world_models

}  // namespace shooters_edge::client
