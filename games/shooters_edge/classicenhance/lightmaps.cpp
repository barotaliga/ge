// The lightmap stage (lightmaps.hpp): the textures' means, the rebake and its write; the shelf
// packer of the map's own light.
//
// ge:summary The lightmap stage's texture means, rebake and write; the own light's shelf packer
// ge:keywords lightmap atlas shelf pack write gerb rebake texture-means
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#include "shooters_edge/classicenhance/lightmaps.hpp"
#include "brush/srgb.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <vector>

#include "brush/lights.hpp"
#include "core/libm/libm.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"

namespace ge::classicenhance {

assets::Image pack_lightmaps(const brush::Map& map, int max_width) {
  struct Place {
    int x, y;
  };
  std::vector<Place> at(map.lightmaps.size());
  int x = 0, y = 0, row = 0, width = 1;
  for (size_t i = 0; i < map.lightmaps.size(); i++) {
    const int w = int(map.lightmaps[i].width) + 2, h = int(map.lightmaps[i].height) + 2;
    if (x + w > max_width && x > 0) {
      x = 0;
      y += row;
      row = 0;
    }
    at[i] = {x + 1, y + 1};
    x += w;
    row = std::max(row, h);
    width = std::max(width, x);
  }
  const int height = std::max(1, y + row);
  assets::Image img{width, height, std::vector<uint8_t>(size_t(width) * size_t(height) * 4, 0)};
  for (size_t i = 0; i < map.lightmaps.size(); i++) {
    const brush::Lightmap& lm = map.lightmaps[i];
    for (uint32_t ly = 0; ly < lm.height; ly++) {
      for (uint32_t lx = 0; lx < lm.width; lx++) {
        const size_t src = lm.offset + (size_t(ly) * lm.width + lx) * 3;
        if (src + 2 >= map.light_rgb.size()) continue;
        const size_t dst =
            (size_t(at[i].y + int(ly)) * size_t(width) + size_t(at[i].x + int(lx))) * 4;
        img.rgba[dst] = map.light_rgb[src];
        img.rgba[dst + 1] = map.light_rgb[src + 1];
        img.rgba[dst + 2] = map.light_rgb[src + 2];
        img.rgba[dst + 3] = 255;
      }
    }
  }
  return img;
}

namespace {

double linear_of(uint8_t v) { return brush::srgb_decode(v); }

// The surface flag a sky's faces carry (`surfaceparm sky`).
constexpr uint32_t kSkyFlag = 0x4;

// The mean of RGBA pixels, in linear light or (`stored`) as the bytes are; false when there are
// none.
bool rgba_mean(const std::vector<uint8_t>& px, double mean[3], bool stored = false) {
  if (px.size() < 4) return false;
  double sum[3] = {0, 0, 0}, n = 0;
  for (size_t i = 0; i + 3 < px.size(); i += 4) {
    for (int k = 0; k < 3; k++)
      sum[k] += stored ? double(px[i + size_t(k)]) / 255 : linear_of(px[i + size_t(k)]);
    n += 1;
  }
  for (int k = 0; k < 3; k++) mean[k] = sum[k] / n;
  return true;
}

// The mean of the cache's enhanced albedo of `name` in linear light; false when there is none.
bool cached_mean(const std::filesystem::path& cache, std::string_view name, double mean[3]) {
  if (cache.empty() || name.empty()) return false;
  const std::optional<lab::Picture> pic = lab::read_png(
      (cache / "textures" / classic::safe_name(std::string(name)) / "albedo.png").string());
  return pic && rgba_mean(pic->rgba, mean);
}

// `name` without its ending.
std::string_view stem_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos || name.find('/', dot) != std::string_view::npos) return name;
  return name.substr(0, dot);
}

}  // namespace

std::vector<std::array<float, 3>> texture_means(const brush::Map& map,
                                                const std::filesystem::path& cache,
                                                std::span<const uint8_t> palette) {
  std::vector<std::array<float, 3>> out(map.textures.size(), {0.5f, 0.5f, 0.5f});
  for (size_t t = 0; t < map.textures.size(); t++) {
    const brush::Texture& tex = map.textures[t];
    double sum[3] = {0, 0, 0}, n = 0, mean[3];
    if (cached_mean(cache, tex.name, mean)) {
      for (int k = 0; k < 3; k++) sum[k] = mean[k];
      n = 1;
    } else if (palette.size() >= 768) {
      for (const uint8_t ix : tex.indexed) {
        for (int k = 0; k < 3; k++) sum[k] += linear_of(palette[size_t(ix) * 3 + size_t(k)]);
        n += 1;
      }
    }
    if (n > 0) {
      for (int k = 0; k < 3; k++) out[t][size_t(k)] = float(sum[k] / n);
    }
  }
  return out;
}

PictureMean picture_means(const std::filesystem::path& cache,
                          const classic::content::SearchPath* files) {
  return [cache, files](std::string_view name, double mean[3]) {
    if (name.empty()) return false;
    if (files != nullptr) {
      const std::optional<assets::Image> pic = classic::content::open_picture(*files, name);
      if (pic && rgba_mean(pic->rgba, mean, true)) return true;
    }
    return cached_mean(cache, stem_of(name), mean);
  };
}

brush::Map46Lights lights_46(const brush::Map& map, const brush::MaterialBook& book,
                             const PictureMean& mean_of) {
  std::vector<brush::SurfaceLight> by_texture(map.textures.size());
  const brush::Sun* sun = nullptr;
  for (size_t t = 0; t < map.textures.size(); t++) {
    const brush::Material* m = book.find(map.textures[t].name);
    if (m == nullptr || m->refused()) continue;
    if (sun == nullptr && m->sun.set) sun = &m->sun;
    if (!(m->surface_light > 0)) continue;
    brush::SurfaceLight& sl = by_texture[t];
    sl.strength = m->surface_light;
    sl.subdivide = m->light_subdivide;
    sl.sky = m->sky || (m->surface_flags & kSkyFlag) != 0;
    // The light's colour: its light picture's mean, else its editor picture's, else the picture
    // of its own name (each as its bytes are stored, as the compile takes it), else white;
    // brightest channel 1.
    double c[3] = {1, 1, 1};
    bool found = false;
    for (const std::string_view name :
         {std::string_view(m->light_image), std::string_view(m->editor_image),
          std::string_view(map.textures[t].name)})
      if (!found && mean_of) found = mean_of(name, c);
    if (!found)
      for (double& v : c) v = 1;
    const double top = std::max({c[0], c[1], c[2]});
    for (int k = 0; k < 3; k++) sl.colour[k] = top > 0 ? c[k] / top : 1;
  }
  return brush::map46_bake_lights(map, by_texture, sun);
}

bool light_map(const brush::Map& map, const std::string& name, const std::filesystem::path& dir,
               std::span<const std::array<float, 3>> albedo, std::string* error,
               const LightmapOptions& options, brush::Rebaked* out, size_t* bytes,
               const brush::Map46Lights* lights46) {
  brush::RebakeInput in;
  in.albedo.assign(albedo.begin(), albedo.end());
  if (lights46 != nullptr) {
    in.lights = lights46->lights;
    for (int k = 0; k < 3; k++) in.sky[k] = lights46->sky[k];
  } else {
    in.lights = brush::map_bake_lights(map);
  }
  brush::RebakeOptions ro;
  ro.luxel_m = options.luxel_m;
  ro.bake.samples = options.samples;
  ro.bake.bounces = options.bounces;
  brush::Rebaked baked;
  if (!brush::rebake_map(map, in, ro, &baked, error)) {
    *error = name + ": " + *error;
    return false;
  }
  const std::vector<uint8_t> file = brush::write_rebaked(baked);
  const std::filesystem::path at = dir / (classic::safe_name(name) + ".gerb");
  if (!classic::write_whole(at, file)) {
    *error =
        "cannot write " + at.string() + "; check the cache folder is writable (GE_CLASSIC_CACHE)";
    return false;
  }
  if (bytes) *bytes = file.size();
  if (out) *out = std::move(baked);
  return true;
}

}  // namespace ge::classicenhance
