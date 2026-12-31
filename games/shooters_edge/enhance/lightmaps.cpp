// The lightmap stage (lightmaps.hpp): the textures' means, the rebake and its write.
//
// ge:summary The lightmap stage's texture means, rebake and write
// ge:keywords lightmap write gerb rebake texture-means
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#include "shooters_edge/enhance/lightmaps.hpp"
#include "bsp/srgb.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <vector>

#include "bsp/lights.hpp"
#include "bsp/living_lamps.hpp"
#include "core/libm/libm.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"

namespace ge::enhance {

namespace {

double linear_of(uint8_t v) { return bsp::srgb_decode(v); }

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
  const std::filesystem::path file = classic::texture_file(name);
  std::optional<lab::Picture> pic;
  for (const std::filesystem::path& dir : classic::program_dirs(cache))
    if (!pic) pic = lab::read_png((dir / file).string());
  return pic && rgba_mean(pic->rgba, mean);
}

// `name` without its ending.
std::string_view stem_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos || name.find('/', dot) != std::string_view::npos) return name;
  return name.substr(0, dot);
}

}  // namespace

std::vector<std::array<float, 3>> texture_means(const bsp::Map& map,
                                                const std::filesystem::path& cache,
                                                std::span<const uint8_t> palette) {
  std::vector<std::array<float, 3>> out(map.textures.size(), {0.5f, 0.5f, 0.5f});
  for (size_t t = 0; t < map.textures.size(); t++) {
    const bsp::Texture& tex = map.textures[t];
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

bsp::Map46Lights lights_46(const bsp::Map& map, const bsp::MaterialBook& book,
                           const PictureMean& mean_of) {
  const bsp::MaterialLights lit = bsp::material_lights(map, book, mean_of);
  return bsp::map46_bake_lights(map, lit.by_texture, lit.sun.set ? &lit.sun : nullptr);
}

bool light_map(const bsp::Map& map, const std::string& name, const std::filesystem::path& dir,
               std::span<const std::array<float, 3>> albedo, std::string* error,
               const LightmapOptions& options, bsp::Rebaked* out, size_t* bytes,
               const bsp::Map46Lights* lights46, const std::vector<bsp::TextureGlow>* sourced) {
  bsp::RebakeInput in;
  in.albedo.assign(albedo.begin(), albedo.end());
  if (sourced != nullptr) {
    in.lights = bsp::sourced_bake_lights(map, *sourced);
  } else if (lights46 != nullptr) {
    in.lights = lights46->lights;
    for (int k = 0; k < 3; k++) in.sky[k] = lights46->sky[k];
  } else {
    in.lights = bsp::map_bake_lights(map);
  }
  bsp::RebakeOptions ro;
  ro.luxel_m = options.luxel_m;
  ro.bake.samples = options.samples;
  ro.bake.bounces = options.bounces;
  ro.bake.leg = options.leg;
  ro.bake.beside_a_game = true;
  bsp::Rebaked baked;
  if (!bsp::rebake_map(map, in, ro, &baked, error)) {
    if (!options.leg.given_up()) *error = name + ": " + *error;
    return false;
  }
  const std::vector<uint8_t> file = bsp::write_rebaked(baked);
  const std::filesystem::path at =
      dir /
      (classic::safe_name(name) + (sourced != nullptr ? classic::kSourcedRebake : "") + ".gerb");
  if (!classic::write_whole(at, file)) {
    *error =
        "cannot write " + at.string() + "; check the cache folder is writable (GE_CLASSIC_CACHE)";
    return false;
  }
  if (bytes) *bytes = file.size();
  if (out) *out = std::move(baked);
  return true;
}

bool sourced_light(const bsp::Map& map) { return map.family != bsp::Family::v46; }

}  // namespace ge::enhance
