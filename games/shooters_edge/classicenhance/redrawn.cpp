// A wall's texture redrawn large (redrawn.hpp).
//
// ge:summary The grower's maps as a cache's surface set, and which textures it leaves alone
// ge:keywords redrawn redraw_texture blueprint grow pack kind material glow workers memory
// ge:skill classicenhance textures
// ge:test tests/shooters_edge_classicenhance_redrawn_test.cpp
#include "shooters_edge/classicenhance/redrawn.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "blueprint/draw.hpp"
#include "blueprint/maps.hpp"
#include "blueprint/material.hpp"
#include "shooters_edge/classicenhance/texture_set.hpp"

namespace ge::classicenhance {

namespace bp = ge::blueprint;

namespace {

constexpr int kSmallest = 16;  // texels a side: under it there is no shape to trace
constexpr size_t kLargest = size_t{4096} * 4096;   // texels drawn, one texture
constexpr size_t kTogether = size_t{4096} * 4096;  // and those drawn at once: about 8 GB

size_t drawn_texels(const PackTexture& t, int scale) {
  return size_t(t.width) * size_t(t.height) * size_t(scale) * size_t(scale);
}

// Parts of a full-colour game's texture paths whose pictures are no surface: they move, burn or
// are what a shiny wall mirrors. Such a game marks its skies and liquids by their materials, not on
// the texture. (A window named for the light through it, `skylight`, is a surface.)
constexpr std::string_view kNoSurface[] = {"/skies/", "/liquid", "/effects/", "flame", "fire",
                                           "fog",     "envmap",  "_env",      "beam_"};

// `part`, in lower case, somewhere in `name`, whatever its case.
bool holds(std::string_view name, std::string_view part) {
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
  return std::search(name.begin(), name.end(), part.begin(), part.end(),
                     [low](char a, char b) { return low(a) == b; }) != name.end();
}

bp::Kind kind_of(const PackTexture& t, Material material) {
  const bp::Kind named = bp::kind_of_name(t.name);
  if (named != bp::Kind::unknown) return named;
  constexpr std::pair<Material, bp::Kind> kKinds[] = {{Material::metal, bp::Kind::metal},
                                                      {Material::wood, bp::Kind::wood},
                                                      {Material::stone, bp::Kind::stone}};
  for (const auto& [m, kind] : kKinds)
    if (m == material) return kind;
  return bp::Kind::unknown;
}

// One channel of `map` in all three colours, opaque.
assets::Image channel(const std::vector<uint8_t>& map, int w, int h, size_t c) {
  assets::Image out{w, h, std::vector<uint8_t>(map.size(), 255)};
  for (size_t i = 0; i < map.size(); i += 4)
    out.rgba[i] = out.rgba[i + 1] = out.rgba[i + 2] = map[i + c];
  return out;
}

}  // namespace

bool left_as_enhanced(const PackTexture& t, Material material, int scale) {
  if (material == Material::liquid || material == Material::sky) return true;
  if (t.width < kSmallest || t.height < kSmallest || drawn_texels(t, scale) > kLargest) return true;
  if (bp::kind_of_name(t.name) == bp::Kind::fluid) return true;
  if (t.indexed.empty())
    for (const std::string_view part : kNoSurface)
      if (holds(t.name, part)) return true;
  return false;
}

Enhanced redraw_texture(const PackTexture& t, Material material, const classic::Palette& palette,
                        const classic::UpscalerRow& /*by*/, const EnhanceOptions& o) {
  const assets::Image picture = picture_of(t, palette);
  bp::GrowOptions how;
  how.scale = std::clamp(o.scale, 1, 8);
  how.kind = kind_of(t, material);
  how.relief = float(o.relief);
  bp::MapSet maps = bp::pack(bp::grow(bp::planes_of(picture.rgba, t.width, t.height), how));
  Enhanced out;
  out.material = material;
  out.height = {maps.w, maps.h, std::move(maps.height)};
  out.normal = {maps.w, maps.h, std::move(maps.normal)};
  out.roughness = channel(maps.orm, maps.w, maps.h, 1);
  // The glow: the kernel's own picture of the lit texels, when there are any.
  const bool lit = std::any_of(t.glow.begin(), t.glow.end(), [](uint8_t g) { return g > 127; }) ||
                   std::any_of(t.indexed.begin(), t.indexed.end(),
                               [&o](uint8_t k) { return k >= o.fullbright_first; });
  if (lit) {
    EnhanceOptions kernel = o;
    kernel.network = nullptr;
    Enhanced e = t.indexed.empty() ? enhance_texture(t.name, material, picture, t.glow, kernel)
                                   : enhance_texture(t.name, material, t.indexed, t.width, t.height,
                                                     palette, kernel);
    out.glows = e.glows;
    out.emissive = std::move(e.emissive);
  }
  out.albedo = {maps.w, maps.h, std::move(maps.colour)};
  return out;
}

size_t redraw_workers(std::span<const PackTexture> textures, int scale) {
  size_t largest = 1;
  for (const PackTexture& t : textures) largest = std::max(largest, drawn_texels(t, scale));
  const size_t cores = std::max<size_t>(std::thread::hardware_concurrency(), 2) - 1;
  return std::clamp<size_t>(kTogether / largest, 1, cores);
}

}  // namespace ge::classicenhance
