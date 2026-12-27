// The maps a player gives with a texture (own_maps.hpp).
//
// ge:summary Reads the player's normal, height, gloss, roughness and glow pictures into one relief
// ge:keywords own-maps companion normal-map bump-map gloss roughness luma
// ge:skill classic
// ge:test tests/classic_content_own_maps_test.cpp
#include "shooters_edge/classic/content/own_maps.hpp"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/own_pictures.hpp"

namespace ge::classic::content {

namespace {

int grey(const uint8_t* t) { return (int(t[0]) * 77 + int(t[1]) * 150 + int(t[2]) * 29) >> 8; }

// The first of `places` with one of `endings` on it.
std::optional<assets::Image> beside(const SearchPath& files, std::span<const std::string> places,
                                    std::string_view over,
                                    std::initializer_list<std::string_view> endings) {
  std::vector<std::string> names;
  for (const std::string& p : places)
    for (const std::string_view e : endings) names.push_back(p + std::string(e));
  std::optional<OwnPicture> got = own_picture(files, names, "the surface without it", over);
  if (!got) return std::nullopt;
  return std::move(got->image);
}

}  // namespace

brush::SurfaceMaps own_maps(const SearchPath& files, std::span<const std::string> places,
                            std::string_view over) {
  brush::SurfaceMaps out;
  const std::optional<assets::Image> normal = beside(files, places, over, {"_norm", "_normal"});
  const std::optional<assets::Image> bump = beside(files, places, over, {"_bump", "_height"});
  const std::optional<assets::Image> rough = beside(files, places, over, {"_rough", "_roughness"});
  const std::optional<assets::Image> gloss =
      rough ? std::nullopt : beside(files, places, over, {"_gloss"});
  if (std::optional<assets::Image> glow = beside(files, places, over, {"_luma", "_glow"})) {
    out.glow_width = uint32_t(glow->width);
    out.glow_height = uint32_t(glow->height);
    out.glow = std::move(glow->rgba);
  }
  for (const auto* img : {&normal, &bump, &rough, &gloss}) {
    if (!*img) continue;
    out.width = std::max(out.width, uint32_t((*img)->width));
    out.height = std::max(out.height, uint32_t((*img)->height));
  }
  if (out.width == 0) return out;
  const size_t texels = size_t(out.width) * out.height;
  out.rgba.resize(texels * 4);
  for (size_t i = 0; i < texels; ++i) {  // flat, at the top, dull
    out.rgba[i * 4] = out.rgba[i * 4 + 1] = 128;
    out.rgba[i * 4 + 2] = 255;
    out.rgba[i * 4 + 3] = 191;
  }
  const auto sized = [&](const assets::Image& img) {
    return brush::resized_picture(img.rgba, uint32_t(img.width), uint32_t(img.height), out.width,
                                  out.height);
  };
  if (normal) {
    const std::vector<uint8_t> n = sized(*normal);
    bool low = false;  // some of its alpha is not whole: it is the height
    for (size_t i = 0; i < n.size(); i += 4) {
      out.rgba[i] = n[i];
      out.rgba[i + 1] = n[i + 1];
      low = low || n[i + 3] < 255;
    }
    if (low)
      for (size_t i = 0; i < n.size(); i += 4) out.rgba[i + 2] = n[i + 3];
    out.normal = true;
    out.tall = low;
  }
  if (bump) {
    const std::vector<uint8_t> b = sized(*bump);
    for (size_t i = 0; i < b.size(); i += 4) out.rgba[i + 2] = uint8_t(grey(&b[i]));
    out.tall = true;
    if (!normal) brush::normals_from_height(out.rgba, out.width, out.height);
    out.normal = true;
  }
  if (rough || gloss) {
    const std::vector<uint8_t> r = sized(rough ? *rough : *gloss);
    for (size_t i = 0; i < r.size(); i += 4)
      out.rgba[i + 3] = uint8_t(rough ? grey(&r[i]) : 255 - grey(&r[i]));
    out.rough = true;
  }
  return out;
}

}  // namespace ge::classic::content
