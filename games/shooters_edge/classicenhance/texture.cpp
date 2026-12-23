// The texture enhancer (texture.hpp): what a texture is made of, and the grower's maps as a surface
// set.
//
// ge:summary The texture enhancer: the material by name, the grower's maps, the glow, the memory
// ge:keywords enhance_texture grow_large blueprint material name kind glow emissive memory budget
// ge:skill classicenhance textures
// ge:test tests/shooters_edge_classicenhance_texture_test.cpp
#include "shooters_edge/classicenhance/texture.hpp"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "blueprint/material.hpp"

namespace ge::classicenhance {

namespace bp = ge::blueprint;

namespace {

bool has(std::string_view name, std::string_view word) {
  return name.find(word) != std::string_view::npos;
}

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// The texels drawn at once by every thread together: about 5 GB at the grower's peak. One larger
// than all of it is drawn alone.
constexpr size_t kTogether = size_t{4096} * 4096;

// The most a liquid's roughness map holds, of 255.
constexpr int kLiquidRoughest = 36;

// Room for a picture's texels while it is drawn.
class Room {
 public:
  explicit Room(size_t texels) : texels_(texels) {
    std::unique_lock held(mutex());
    freed().wait(held, [&] { return taken() == 0 || taken() + texels_ <= kTogether; });
    taken() += texels_;
  }
  ~Room() {
    {
      const std::lock_guard held(mutex());
      taken() -= texels_;
    }
    freed().notify_all();
  }
  Room(const Room&) = delete;
  Room& operator=(const Room&) = delete;

 private:
  static std::mutex& mutex() {
    static std::mutex m;
    return m;
  }
  static std::condition_variable& freed() {
    static std::condition_variable c;
    return c;
  }
  static size_t& taken() {
    static size_t t = 0;
    return t;
  }
  size_t texels_;
};

bp::Kind kind_of(std::string_view name, Material material) {
  if (material == Material::liquid) return bp::Kind::fluid;
  if (const bp::Kind named = bp::kind_of_name(name); named != bp::Kind::unknown) return named;
  constexpr std::pair<Material, bp::Kind> kKinds[] = {{Material::metal, bp::Kind::metal},
                                                      {Material::wood, bp::Kind::wood},
                                                      {Material::stone, bp::Kind::stone}};
  for (const auto& [m, kind] : kKinds)
    if (m == material) return kind;
  return bp::Kind::unknown;
}

// One channel of `map` in all three colours, opaque, `most` its largest value.
assets::Image channel(const std::vector<uint8_t>& map, int w, int h, size_t c, int most = 255) {
  assets::Image out{w, h, std::vector<uint8_t>(map.size(), 255)};
  for (size_t i = 0; i < map.size(); i += 4)
    out.rgba[i] = out.rgba[i + 1] = out.rgba[i + 2] = uint8_t(std::min<int>(map[i + c], most));
  return out;
}

}  // namespace

int fitted_scale(int w, int h, int scale) {
  int k = 8;
  while (k > 1 && (k > scale || std::max(w, h) * k > kLargestSide)) k /= 2;
  return k;
}

bp::MapSet grow_large(const assets::Image& rgba, const bp::PictureOptions& how,
                      const std::vector<uint8_t>& glow) {
  const size_t k = size_t(how.grow.scale);
  const Room room(size_t(rgba.width) * size_t(rgba.height) * k * k);
  return bp::grow_picture(rgba.rgba, rgba.width, rgba.height, how, glow);
}

const char* material_name(Material m) {
  switch (m) {
    case Material::stone:
      return "stone";
    case Material::metal:
      return "metal";
    case Material::wood:
      return "wood";
    case Material::liquid:
      return "liquid";
    case Material::sky:
      return "sky";
    case Material::other:
      return "other";
  }
  return "other";
}

namespace {

bool any_in(const std::string& name, std::span<const std::string_view> words) {
  for (const std::string_view w : words) {
    if (has(name, w)) return true;
  }
  return false;
}

}  // namespace

Material material_of(std::string_view raw, const TextureMarks& marks,
                     const classic::content::MaterialWords& words) {
  if (marks.liquid) return Material::liquid;
  if (marks.sky) return Material::sky;
  const std::string name = lower(raw);
  if (any_in(name, words.metal)) return Material::metal;
  if (any_in(name, words.wood)) return Material::wood;
  if (any_in(name, words.stone)) return Material::stone;
  return Material::other;
}

TextureMarks marks_by_name(std::string_view raw) {
  const std::string name = lower(raw);
  return {.sky = name.rfind("sky", 0) == 0, .liquid = !name.empty() && name[0] == '*'};
}

Material material_of(std::string_view name) { return material_of(name, marks_by_name(name)); }

bool never_drawn(std::string_view raw) {
  const std::string name = lower(raw);
  return name == "trigger" || name == "clip" || name == "hint" || name == "skip" ||
         name == "origin";
}

Enhanced enhance_texture(std::string_view name, std::span<const uint8_t> indexed, int width,
                         int height, const classic::Palette& palette, const EnhanceOptions& o) {
  return enhance_texture(name, material_of(name), indexed, width, height, palette, o);
}

Enhanced enhance_texture(std::string_view name, Material material, std::span<const uint8_t> indexed,
                         int width, int height, const classic::Palette& palette,
                         const EnhanceOptions& o) {
  std::vector<uint8_t> glow(size_t(width) * size_t(height));
  for (size_t i = 0; i < std::min(glow.size(), indexed.size()); i++)
    glow[i] = indexed[i] >= o.fullbright_first ? 255 : 0;
  return enhance_texture(name, material, classic::to_rgba(indexed, width, height, palette), glow,
                         o);
}

Enhanced enhance_texture(std::string_view name, Material material, const assets::Image& rgba,
                         std::span<const uint8_t> glow, const EnhanceOptions& o) {
  bp::PictureOptions how;
  how.grow.scale = fitted_scale(rgba.width, rgba.height, o.scale);
  // A skin is many things at once, and its name is its model's: the picture alone tells them apart.
  how.grow.kind = o.tiles ? kind_of(name, material) : bp::Kind::unknown;
  how.grow.relief = float(o.relief) * (material == Material::liquid ? 0.3f : 1.0f);
  how.tiles_x = how.tiles_y = o.tiles;
  std::vector<uint8_t> lit;
  if (std::any_of(glow.begin(), glow.end(), [](uint8_t g) { return g > 127; })) {
    lit.resize(size_t(rgba.width) * size_t(rgba.height));
    for (size_t i = 0; i < std::min(lit.size(), glow.size()); i++) lit[i] = glow[i] > 127 ? 255 : 0;
  }
  bp::MapSet maps = o.draw(rgba, how, lit);
  Enhanced out;
  out.material = material;
  out.glows = !lit.empty();
  if (material != Material::sky) {
    out.height = {maps.w, maps.h, std::move(maps.height)};
    out.normal = {maps.w, maps.h, std::move(maps.normal)};
    // A liquid shines whatever is painted on it: the grower reads a painted ripple as a rough bump.
    out.roughness =
        channel(maps.orm, maps.w, maps.h, 1, material == Material::liquid ? kLiquidRoughest : 255);
  }
  if (out.glows) out.emissive = {maps.w, maps.h, std::move(maps.glow)};
  out.albedo = {maps.w, maps.h, std::move(maps.colour)};
  return out;
}

}  // namespace ge::classicenhance
