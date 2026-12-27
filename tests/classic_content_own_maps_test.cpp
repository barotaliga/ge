// The maps a player gives beside a texture (games/shooters_edge/classic/content/own_maps.hpp): each
// by either spelling, in the texture's places; a normal map with its height in its alpha; a height
// picture turned into normals; gloss as roughness turned over, a roughness picture before it; a
// glow picture kept at its own size; none given, none read.
//
// ge:summary Tests the player's normal, height, gloss, roughness and glow pictures read into one
// ge:keywords test own-maps companion norm-map bump-map gloss-map rough-map luma-map suffix
// ge:skill classic testing
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/own_maps.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;

namespace {

std::vector<uint8_t> flat(int side, std::vector<uint8_t> texel) {
  ge::assets::Image img{side, side, {}};
  for (int i = 0; i < side * side; ++i) img.rgba.insert(img.rgba.end(), texel.begin(), texel.end());
  return ge::assets::encode_tga(img, true);
}

ct::SearchPath with(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& given) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> items;
  items.reserve(given.size());
  for (const auto& [name, bytes] : given) items.emplace_back("textures/" + name + ".tga", bytes);
  ct::SearchPath files;
  std::string error;
  CHECK_MSG(ct::add_archive(files, "p.pk3", ge::vfs::write_stored_zip(items), error), error);
  return files;
}

ge::brush::SurfaceMaps maps_of(const ct::SearchPath& files) {
  return ct::own_maps(files, std::vector<std::string>{"textures/dm3/w", "textures/w"});
}

}  // namespace

TEST(a_textures_maps_are_read_by_their_endings) {
  const ge::brush::SurfaceMaps m = maps_of(with({{"w_norm", flat(4, {200, 90, 240, 60})},
                                                 {"dm3/w_gloss", flat(2, {255, 255, 255, 255})},
                                                 {"w_luma", flat(8, {0, 250, 0, 255})}}));
  CHECK(m.normal && m.tall && m.rough && m.width == 4 && m.height == 4);
  CHECK(m.rgba.size() == 64 && m.rgba[0] == 200 && m.rgba[1] == 90 && m.rgba[2] == 60);
  CHECK(m.rgba[3] <= 1);  // all gloss: no roughness
  CHECK(m.glow_width == 8 && m.glow.size() == 256 && m.glow[1] == 250);
}

TEST(the_other_spellings_are_the_same_maps) {
  const ge::brush::SurfaceMaps m = maps_of(with({{"w_normal", flat(4, {200, 90, 240, 255})},
                                                 {"w_roughness", flat(4, {80, 80, 80, 255})},
                                                 {"w_gloss", flat(4, {80, 80, 80, 255})},
                                                 {"w_glow", flat(4, {9, 9, 9, 255})}}));
  CHECK(m.normal && !m.tall && m.rough);  // a whole alpha is no height
  CHECK(m.rgba[2] == 255 && m.rgba[3] == 80 && m.glow.size() == 64);
}

TEST(a_height_picture_makes_the_normals) {
  // A ridge down the middle: its left side leans left, its right side right.
  ge::assets::Image ridge{8, 8, std::vector<uint8_t>(256, 255)};
  for (size_t i = 0; i < 64; ++i)
    for (size_t c = 0; c < 3; ++c) ridge.rgba[i * 4 + c] = i % 8 == 4 ? 255 : 0;
  const ge::brush::SurfaceMaps m = maps_of(with({{"w_bump", ge::assets::encode_tga(ridge, true)}}));
  CHECK(m.normal && m.tall && !m.rough);
  CHECK(m.rgba[12] < 60 && m.rgba[20] > 195 && m.rgba[18] == 255);
  CHECK(m.rgba[4] == 128 && m.rgba[5] == 128);
}

TEST(a_texture_with_no_maps_has_none) {
  CHECK(!maps_of(with({{"w", flat(4, {1, 2, 3, 255})}})).any());
}
