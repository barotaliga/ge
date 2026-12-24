// The lightmap atlas (kits/brush/app/draw_data_atlas.cpp, `place_lightmaps`): a small map's is
// 2048 luxels wide; one whose faces and light styles would stack it taller than a graphics card
// takes is wider, every face still inside its layer and none on another, its light where its
// place says.
//
// ge:summary Tests the lightmap atlas's width: 2048, wider where a large map would be too tall
// ge:keywords test brush lightmap-atlas light-styles layers texture-limit place_lightmaps
// ge:skill brush testing
// ge:test tests/brush_light_atlas_test.cpp
#include <cstdint>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/app/draw_data_internal.hpp"
#include "check.hpp"

namespace ba = ge::brush::app;
namespace dd = ge::brush::app::detail::draw_data;

namespace {

constexpr uint32_t kSide = 18;  // luxels, the largest a face of the first family has

// A map of `faces` full-size faces, the last with four styles, their luxels all one red but the
// last face's fourth style, green.
ba::Scene lit_faces(uint32_t faces) {
  ba::Scene s;
  s.map.family = ge::brush::Family::v29;
  const uint32_t one = kSide * kSide * 3;
  s.map.light_rgb.assign(size_t{one} * 5, 0);
  for (size_t i = 0; i < s.map.light_rgb.size(); i += 3)
    s.map.light_rgb[i + (i >= size_t{one} * 4 ? 1 : 0)] = 200;
  s.map.lightmaps.assign(faces, {.width = kSide, .height = kSide, .offset = 0});
  s.map.lightmaps.back().offset = one;
  ge::brush::Surface last;
  last.lightmap = int32_t(faces - 1);
  last.styles = 4;
  s.map.surfaces.push_back(last);
  return s;
}

}  // namespace

TEST(a_small_maps_atlas_is_2048_wide) {
  ba::Scene s = lit_faces(300);
  const ba::TextureSource none;
  dd::Loading l(s, none);
  dd::place_lightmaps(l);
  CHECK(s.light.width == 2048 && s.light_layers == 4);
  CHECK(s.light.height == 3 * (kSide + 2) * 4);  // 102 faces a row
}

TEST(a_large_maps_atlas_is_wider_and_never_too_tall) {
  constexpr uint32_t kFaces = 11000;  // 108 rows of 20 luxels, four layers: 8640 at 2048 wide
  ba::Scene s = lit_faces(kFaces);
  const ba::TextureSource none;
  dd::Loading l(s, none);
  dd::place_lightmaps(l);
  CHECK(s.light.width == 4096 && s.light.height <= dd::kMostSide);
  const uint32_t layer = s.light.height / s.light_layers;
  // Every face inside the first layer, on squares of its own.
  constexpr uint32_t kCell = kSide + 2;
  std::vector<bool> taken(size_t{s.light.width / kCell} * (layer / kCell));
  uint32_t outside = 0, shared = 0;
  for (const dd::LmPlace& p : l.lm_at) {
    outside += p.x + kCell > s.light.width || p.y + kCell > layer;
    const size_t cell = size_t{p.y / kCell} * (s.light.width / kCell) + p.x / kCell;
    if (cell >= taken.size() || p.x % kCell != 0 || p.y % kCell != 0) continue;
    shared += taken[cell];
    taken[cell] = true;
  }
  CHECK(outside == 0 && shared == 0);
  // The last face's styles, one a layer, under its place.
  const dd::LmPlace& at = l.lm_at.back();
  for (uint32_t k = 0; k < 4; k++) {
    const size_t to = (size_t{k * layer + at.y + 5} * s.light.width + at.x + 5) * 4;
    CHECK(s.light.levels[0][to] == (k < 3 ? 200 : 0));
    CHECK(s.light.levels[0][to + 1] == (k < 3 ? 0 : 200));
  }
}
