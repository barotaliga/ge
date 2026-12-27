// The maps made for a player's own textures (own_maps.hpp).
//
// ge:summary Makes, keeps and lays the maps a player's own texture lacks
// ge:keywords own-textures own-maps make_own_maps fill_own_maps fine-marks slopes xxh64
// ge:skill classicenhance textures
// ge:test tests/shooters_edge_classicenhance_own_maps_test.cpp
#include "shooters_edge/classicenhance/own_maps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <system_error>
#include <utility>

#include "core/parallel.hpp"
#include "core/read_file.hpp"
#include "lab/png.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"

namespace ge::classicenhance {

namespace fs = std::filesystem;

namespace {

// How far round a texel its light is compared with, and how deep the whole range of light is cut.
constexpr int kMarksReach = 3;
constexpr float kMarksDepth = 1.6f;    // texels
constexpr float kMarksHeight = 0.35f;  // the share of the height map they take

fs::path folder_of(const fs::path& root) {
  return (root.empty() ? classic::default_cache_root() : root) / "own-textures";
}

std::string key_of(const brush::MapPicture& p) {
  char text[64];
  std::snprintf(text, sizeof text, "%d-%ux%u-%016llx", kMakesOwnMaps, p.rgba_width, p.rgba_height,
                static_cast<unsigned long long>(save::xxh64(p.rgba.data(), p.rgba.size())));
  return text;
}

bool lacks_maps(const brush::MapPicture& p) {
  const TextureMarks marks = marks_by_name(p.name);
  return p.own && !p.rgba.empty() && p.shine.empty() && !marks.liquid && !marks.sky &&
         !(p.maps.normal && p.maps.tall && p.maps.rough);
}

// `made` under what the player gave, at the larger size of the two.
void lay_under(brush::SurfaceMaps& maps, const assets::Image& made) {
  const uint32_t w = std::max(maps.width, uint32_t(made.width)),
                 h = std::max(maps.height, uint32_t(made.height));
  std::vector<uint8_t> relief =
      brush::resized_picture(made.rgba, uint32_t(made.width), uint32_t(made.height), w, h);
  std::vector<uint8_t> colours;  // none to lay the glow in: it stays a map of its own
  brush::lay_surface_maps(maps, w, h, colours, relief);
  maps.rgba = std::move(relief);
  maps.width = w, maps.height = h;
  maps.normal = maps.tall = maps.rough = true;
}

// How much each texel of `rgba` is lighter than those round it, -1..1, the picture repeating.
std::vector<float> marks_of(const std::vector<uint8_t>& rgba, int w, int h) {
  std::vector<float> light(size_t(w) * size_t(h));
  for (size_t i = 0; i < light.size(); ++i)
    light[i] = (0.3f * float(rgba[i * 4]) + 0.59f * float(rgba[i * 4 + 1]) +
                0.11f * float(rgba[i * 4 + 2])) /
               255.0f;
  std::vector<float> across(light.size()), out(light.size());
  constexpr float kTaken = 2 * kMarksReach + 1;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      float sum = 0;
      for (int d = -kMarksReach; d <= kMarksReach; ++d)
        sum += light[size_t(y) * size_t(w) + size_t((x + d + w * kMarksReach) % w)];
      across[size_t(y) * size_t(w) + size_t(x)] = sum / kTaken;
    }
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      float sum = 0;
      for (int d = -kMarksReach; d <= kMarksReach; ++d)
        sum += across[size_t((y + d + h * kMarksReach) % h) * size_t(w) + size_t(x)];
      const size_t at = size_t(y) * size_t(w) + size_t(x);
      out[at] = light[at] - sum / kTaken;
    }
  return out;
}

uint8_t byte_of(float v) { return uint8_t(std::clamp(std::lround(v), 0L, 255L)); }

}  // namespace

assets::Image make_own_maps(const assets::Image& picture, const EnhanceOptions& how) {
  // Small enough to read, its shape kept.
  const int longest = std::max(picture.width, picture.height);
  const auto small = [&](int side) {
    return longest <= kReadSide ? side : std::max(1, (side * kReadSide + longest / 2) / longest);
  };
  assets::Image read{small(picture.width), small(picture.height), {}};
  read.rgba =
      brush::resized_picture(picture.rgba, uint32_t(picture.width), uint32_t(picture.height),
                             uint32_t(read.width), uint32_t(read.height));
  blueprint::PictureOptions grow;
  grow.grow.scale = fitted_scale(read.width, read.height, how.scale);
  grow.grow.relief = float(how.relief);
  grow.tiles_x = grow.tiles_y = how.tiles;
  const blueprint::MapSet grown = how.draw(read, grow, {});
  const std::vector<float> marks = marks_of(
      brush::resized_picture(picture.rgba, uint32_t(picture.width), uint32_t(picture.height),
                             uint32_t(grown.w), uint32_t(grown.h)),
      grown.w, grown.h);
  assets::Image out{grown.w, grown.h, std::vector<uint8_t>(marks.size() * 4)};
  const auto mark = [&](int x, int y) {
    return marks[size_t((y + grown.h) % grown.h) * size_t(grown.w) +
                 size_t((x + grown.w) % grown.w)];
  };
  for (int y = 0; y < grown.h; ++y)
    for (int x = 0; x < grown.w; ++x) {
      const size_t at = (size_t(y) * size_t(grown.w) + size_t(x)) * 4;
      // The marks' slopes on the grown shape's: the two leanings added.
      const float nx = float(grown.normal[at]) / 127.5f - 1,
                  ny = float(grown.normal[at + 1]) / 127.5f - 1;
      const float nz = std::sqrt(std::max(0.05f, 1 - nx * nx - ny * ny));
      const float east = (mark(x + 1, y) - mark(x - 1, y)) * 0.5f * kMarksDepth,
                  south = (mark(x, y + 1) - mark(x, y - 1)) * 0.5f * kMarksDepth;
      const float lx = nx / nz - east, ly = ny / nz + south;
      const float whole = 1 / std::sqrt(1 + lx * lx + ly * ly);
      out.rgba[at] = byte_of(127.5f + 127.5f * lx * whole);
      out.rgba[at + 1] = byte_of(127.5f + 127.5f * ly * whole);
      out.rgba[at + 2] = byte_of(float(grown.height[at]) + 255 * kMarksHeight * mark(x, y));
      out.rgba[at + 3] = grown.orm[at + 1];
    }
  return out;
}

bool make_own_maps_file(const OwnMapsWanted& wanted, const fs::path& root,
                        const EnhanceOptions& how) {
  const fs::path folder = folder_of(root);
  std::error_code ec;
  fs::create_directories(folder, ec);
  assets::Image made = make_own_maps(wanted.picture, how);
  // Whole under another name first: a reader never meets half a file.
  const fs::path part = folder / (wanted.key + ".part"), whole = folder / (wanted.key + ".png");
  if (!lab::write_png(part.string(), {made.width, made.height, std::move(made.rgba)})) return false;
  fs::rename(part, whole, ec);
  return !ec;
}

std::vector<OwnMapsWanted> fill_own_maps(std::span<brush::MapPicture> pictures,
                                         const fs::path& root) {
  std::vector<brush::MapPicture*> lacking;
  for (brush::MapPicture& p : pictures)
    if (lacks_maps(p)) lacking.push_back(&p);
  const fs::path folder = folder_of(root);
  std::vector<std::string> keys(lacking.size());
  std::vector<uint8_t> filled(lacking.size(), 0);
  core::parallel_bands(lacking.size(), lacking.size(), [&](size_t begin, size_t end) {
    for (size_t i = begin; i < end; ++i) {
      keys[i] = key_of(*lacking[i]);
      std::vector<uint8_t> bytes;
      if (!core::read_file((folder / (keys[i] + ".png")).string(), bytes)) continue;
      const std::optional<assets::Image> made = assets::decode_png(bytes);
      if (!made || made->width <= 0 || made->height <= 0) continue;
      lay_under(lacking[i]->maps, *made);
      filled[i] = 1;
    }
  });
  std::map<std::string, const brush::MapPicture*> left;
  for (size_t i = 0; i < lacking.size(); ++i)
    if (filled[i] == 0) left.emplace(keys[i], lacking[i]);
  std::vector<OwnMapsWanted> out;
  out.reserve(left.size());
  for (const auto& [key, p] : left)
    out.push_back({key, {int(p->rgba_width), int(p->rgba_height), p->rgba}});
  return out;
}

}  // namespace ge::classicenhance
