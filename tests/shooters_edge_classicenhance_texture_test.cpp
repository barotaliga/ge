// One texture enhanced (games/shooters_edge/classicenhance/texture.hpp), on pictures made here:
// every map at `scale` times the size, from a paletted picture and a full-colour one alike; a flat
// colour stays that colour, flat in height and facing straight out; a hard vertical edge stays hard
// (no texel half way across it a texel away) and its normal map leans across it, not along it; a
// wall tiles and a skin does not; fullbright texels and only they glow; a sky gets an albedo
// alone; a picture that would come out too large is drawn smaller; and the result is the same bits
// every run.
//
// ge:summary Tests the texture enhancer: sizes, flat areas, hard edges, tiling, skins, glow, bits
// ge:keywords test classicenhance texture upscale normal height roughness emissive tile edge
// ge:skill classicenhance testing
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classicenhance/texture.hpp"
#include "shooters_edge_quick_drawer.hpp"

namespace ce = ge::classicenhance;

namespace {

ge::classic::Palette palette() {
  ge::classic::Palette p;
  for (int i = 0; i < 256; i++) {
    p.rgb[size_t(i) * 3] = uint8_t(i);
    p.rgb[size_t(i) * 3 + 1] = uint8_t(i);
    p.rgb[size_t(i) * 3 + 2] = uint8_t(i);
  }
  p.rgb[size_t{230} * 3] = 255;  // a fullbright red
  p.rgb[230 * 3 + 1] = 40;
  p.rgb[230 * 3 + 2] = 20;
  return p;
}

int px(const ge::assets::Image& img, int x, int y, int c = 0) {
  return img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4 + size_t(c)];
}

}  // namespace

TEST(texture_flat_colour_stays_flat) {
  const std::vector<uint8_t> flat(size_t{16} * 16, 120);
  const auto e = ce::enhance_texture("wall_flat", flat, 16, 16, palette());
  CHECK(e.albedo.width == 64 && e.albedo.height == 64);
  CHECK(e.normal.width == 64 && e.height.width == 64 && e.roughness.width == 64);
  for (int y = 0; y < 64; y += 7) {
    for (int x = 0; x < 64; x += 5) {
      CHECK(std::abs(px(e.albedo, x, y) - 120) <= 1);
      CHECK(std::abs(px(e.normal, x, y, 0) - 128) <= 1);
      CHECK(std::abs(px(e.normal, x, y, 1) - 128) <= 1);
      CHECK(px(e.normal, x, y, 2) == 255);
    }
  }
  CHECK(!e.glows);
}

TEST(texture_hard_edge_stays_hard_and_tiles) {
  // Left half dark, right half light: an edge at x = 8 and, tiling, another at x = 0.
  std::vector<uint8_t> edge(size_t{16} * 16);
  for (int y = 0; y < 16; y++) {
    for (int x = 0; x < 16; x++) edge[size_t(y) * 16 + size_t(x)] = x < 8 ? 40 : 200;
  }
  const auto e = ce::enhance_texture("metal_edge", edge, 16, 16, palette());
  // Two output texels either side of the edge at x = 32 are within a few levels of each side.
  for (int y = 0; y < 64; y += 9) {
    CHECK(std::abs(px(e.albedo, 29, y) - 40) <= 12);
    CHECK(std::abs(px(e.albedo, 34, y) - 200) <= 12);
  }
  // The wrapped edge between x = 63 and 0 is as hard as the one in the middle.
  for (int y = 0; y < 64; y += 9) {
    CHECK(std::abs(px(e.albedo, 2, y) - 40) <= 12);
    CHECK(std::abs(px(e.albedo, 61, y) - 200) <= 12);
  }
  // The normal map leans across the edge (red moves) and not along it (green stays).
  int lean = 0;
  for (int x = 26; x < 38; x++) lean = std::max(lean, std::abs(px(e.normal, x, 20, 0) - 128));
  CHECK(lean > 20);
  CHECK(std::abs(px(e.normal, 32, 20, 1) - 128) <= 2);
  CHECK(e.material == ce::Material::metal);
}

TEST(texture_glow_only_where_fullbright) {
  std::vector<uint8_t> lamp(size_t{16} * 16, 60);
  for (int y = 6; y < 10; y++) {
    for (int x = 6; x < 10; x++) lamp[size_t(y) * 16 + size_t(x)] = 230;
  }
  const auto e = ce::enhance_texture("tlight_lamp", lamp, 16, 16, palette());
  CHECK(e.glows);
  CHECK(px(e.emissive, 32, 32, 0) > 200);  // the lamp's middle glows red
  CHECK(px(e.emissive, 4, 4, 0) == 0);     // the wall round it does not
}

TEST(texture_glow_by_the_game_s_fullbright_range) {
  // Quake's palette glows from 224; Quake II's has no fullbright range (its lamps are its maps'
  // surface lights), so the same texels stay lit only by the light.
  const ge::classic::content::Profile* q1 = ge::classic::content::find_profile("q1");
  const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
  CHECK(q1 && q2);
  if (!q1 || !q2) return;
  CHECK(q1->fullbright_first == ge::classic::kFullbrightFirst);
  CHECK(q2->fullbright_first == 256);
  const std::vector<uint8_t> lamp(size_t{16} * 16, 230);
  ce::EnhanceOptions o;
  o.scale = 2;
  o.draw = ge::test::quick_drawer;
  o.fullbright_first = q2->fullbright_first;
  const auto e = ce::enhance_texture("lights/lite1", lamp, 16, 16, palette(), o);
  CHECK(!e.glows);
  o.fullbright_first = q1->fullbright_first;
  CHECK(ce::enhance_texture("lights/lite1", lamp, 16, 16, palette(), o).glows);
}

TEST(texture_sky_and_liquid) {
  const std::vector<uint8_t> pic(size_t{32} * 16, 90);
  ce::EnhanceOptions o;
  o.draw = ge::test::quick_drawer;  // as rough as a wall: a liquid is held smooth whatever is drawn
  const auto sky = ce::enhance_texture("sky4", pic, 32, 16, palette(), o);
  CHECK(sky.material == ce::Material::sky);
  CHECK(sky.albedo.width == 128 && sky.normal.width == 0);
  const auto water = ce::enhance_texture("*water0", pic, 32, 16, palette(), o);
  CHECK(water.material == ce::Material::liquid);
  CHECK(px(water.roughness, 3, 3) == 36);
  CHECK(ce::never_drawn("TRIGGER") && ce::never_drawn("clip") && !ce::never_drawn("tech01_1"));
  CHECK(ce::material_of("wbrick1_5") == ce::Material::stone);
  CHECK(ce::material_of("crate0_side") == ce::Material::wood);
}

TEST(texture_material_by_the_maps_marks_then_the_rows_words) {
  // The marks win over the name: a map that marks a texture a liquid or the sky says what it is,
  // whatever it is called; no mark, and a '*' or "sky" name is only words.
  CHECK(ce::material_of("e1u1/water1_8", {.liquid = true}) == ce::Material::liquid);
  CHECK(ce::material_of("e1u1/sky1", {.sky = true}) == ce::Material::sky);
  CHECK(ce::material_of("*water0", {}) == ce::Material::other);
  // Each content row's words: Quake II calls its floors and gratings its own way.
  const ge::classic::content::MaterialWords& q2 = ge::classic::content::find_profile("q2")->words;
  CHECK(ce::material_of("e1u1/florr1_8", {}, q2) == ce::Material::stone);
  CHECK(ce::material_of("e1u1/ggrat4_2", {}, q2) == ce::Material::metal);
  CHECK(ce::material_of("e1u1/florr1_8", {}) == ce::Material::other);
}

TEST(texture_full_colour_is_drawn_as_a_paletted_one_is) {
  std::vector<uint8_t> blocks(size_t{32} * 32);
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++)
      blocks[size_t(y) * 32 + size_t(x)] =
          uint8_t(y % 16 == 0 || (x + (y / 16) * 8) % 16 == 0 ? 40 : 120 + (x * 7 + y * 13) % 11);
  blocks[size_t{20} * 32 + 9] = 230;  // one texel lights itself
  const ge::assets::Image rgba = ge::classic::to_rgba(blocks, 32, 32, palette());
  std::vector<uint8_t> glow(size_t{32} * 32, 0);
  glow[size_t{20} * 32 + 9] = 255;
  ce::EnhanceOptions o;
  o.scale = 2;
  const auto a = ce::enhance_texture("wbrick1", ce::Material::stone, blocks, 32, 32, palette(), o);
  const auto b = ce::enhance_texture("wbrick1", ce::Material::stone, rgba, glow, o);
  CHECK(a.albedo.rgba == b.albedo.rgba && a.normal.rgba == b.normal.rgba);
  CHECK(a.glows && b.glows && a.emissive.rgba == b.emissive.rgba);
  // Shrunk back, it is still the painted picture.
  double sum = 0, was = 0;
  for (size_t i = 0; i < a.albedo.rgba.size(); i += 4) sum += a.albedo.rgba[i + 1];
  for (const uint8_t v : blocks) was += v == 230 ? 40 : v;
  CHECK(std::abs(sum / (64.0 * 64) - was / (32.0 * 32)) < 4);
}

TEST(texture_a_skin_ends_at_its_sides) {
  // Dark at the left, light at the right: a wall's sides meet, a skin's do not, so its left side
  // stays as dark as it is painted.
  std::vector<uint8_t> ramp(size_t{32} * 32);
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++) ramp[size_t(y) * 32 + size_t(x)] = uint8_t(x < 16 ? 30 : 200);
  ce::EnhanceOptions o;
  o.tiles = false;
  const auto e = ce::enhance_texture("progs/soldier.mdl", ramp, 32, 32, palette(), o);
  CHECK(e.albedo.width == 128 && e.normal.width == 128);
  for (int y = 0; y < 128; y += 9) {
    CHECK(std::abs(px(e.albedo, 0, y) - 30) <= 6);
    CHECK(std::abs(px(e.albedo, 127, y) - 200) <= 6);
  }
}

TEST(texture_scale_is_the_nearest_one_that_fits) {
  CHECK(ce::fitted_scale(64, 64, 4) == 4 && ce::fitted_scale(64, 64, 8) == 8);
  CHECK(ce::fitted_scale(64, 64, 3) == 2 && ce::fitted_scale(64, 64, 0) == 1);
  CHECK(ce::fitted_scale(1024, 512, 8) == 4);  // no side over kLargestSide
  CHECK(ce::fitted_scale(256, 2048, 4) == 2 && ce::fitted_scale(4096, 64, 4) == 1);
}
