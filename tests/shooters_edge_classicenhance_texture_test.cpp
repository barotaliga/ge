// One texture enhanced (games/shooters_edge/classicenhance/texture.hpp), on pictures made here:
// every map at `scale` times the size; a flat colour stays that colour, flat in height and facing
// straight out; a hard vertical edge stays hard (no texel half way across it a texel away) and its
// normal map leans across it, not along it; the picture tiles (its first and last columns agree as
// a neighbour's would); fullbright texels and only they glow; a sky gets an albedo alone; the
// grain never turns a near-black texel into a coloured speck; and the result is the same bits
// every run.
//
// ge:summary Tests the texture enhancer: sizes, flat areas, hard edges, tiling, glow, determinism
// ge:keywords test classicenhance texture upscale normal height roughness emissive tile edge
// ge:skill classicenhance testing
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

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
  ce::EnhanceOptions o;
  o.grain = 0;
  const auto e = ce::enhance_texture("metal_edge", edge, 16, 16, palette(), o);
  // Two output texels either side of the edge at x = 32 are within a few levels of each side.
  for (int y = 0; y < 64; y += 9) {
    CHECK(std::abs(px(e.albedo, 29, y) - 40) <= 12);
    CHECK(std::abs(px(e.albedo, 34, y) - 200) <= 12);
  }
  // The wrapped edge between x = 63 and 0 is drawn like the one in the middle, mirrored.
  for (int k = 0; k < 4; k++) {
    CHECK(std::abs(px(e.albedo, k, 10) - px(e.albedo, 31 - k, 10)) <= 3);
    CHECK(std::abs(px(e.albedo, 63 - k, 10) - px(e.albedo, 32 + k, 10)) <= 3);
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
  o.fullbright_first = q2->fullbright_first;
  const auto e = ce::enhance_texture("lights/lite1", lamp, 16, 16, palette(), o);
  CHECK(!e.glows);
  o.fullbright_first = q1->fullbright_first;
  CHECK(ce::enhance_texture("lights/lite1", lamp, 16, 16, palette(), o).glows);
}

TEST(texture_sky_and_liquid) {
  const std::vector<uint8_t> pic(size_t{32} * 16, 90);
  const auto sky = ce::enhance_texture("sky4", pic, 32, 16, palette());
  CHECK(sky.material == ce::Material::sky);
  CHECK(sky.albedo.width == 128 && sky.normal.width == 0);
  const auto water = ce::enhance_texture("*water0", pic, 32, 16, palette());
  CHECK(water.material == ce::Material::liquid);
  CHECK(px(water.roughness, 3, 3) < 40);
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
  const auto marked =
      ce::enhance_texture("e1u1/water1_8", ce::Material::liquid,
                          std::vector<uint8_t>(size_t{32} * 16, 90), 32, 16, palette());
  CHECK(marked.material == ce::Material::liquid && px(marked.roughness, 3, 3) < 40);
}

TEST(texture_same_bits_every_run) {
  std::vector<uint8_t> noise(size_t{32} * 32);
  uint32_t s = 7;
  for (uint8_t& v : noise) {
    s = s * 1664525u + 1013904223u;
    v = uint8_t(s >> 24);
  }
  const auto a = ce::enhance_texture("rock_noise", noise, 32, 32, palette());
  const auto b = ce::enhance_texture("rock_noise", noise, 32, 32, palette());
  CHECK(a.albedo.rgba == b.albedo.rgba && a.normal.rgba == b.normal.rgba);
  CHECK(a.height.rgba == b.height.rgba && a.roughness.rgba == b.roughness.rgba);
  ce::EnhanceOptions two;
  two.scale = 2;
  CHECK(ce::enhance_texture("rock_noise", noise, 32, 32, palette(), two).albedo.width == 64);
}

TEST(texture_grain_never_turns_a_near_black_texel_into_a_coloured_speck) {
  // A full-colour picture whose dark texels keep a trace of red, (3, 0, 0), beside a lit grey: the
  // grain must brighten or darken them as grey, never blow the trace up into a red speck.
  const int w = 32, h = 32;
  ge::assets::Image rgba{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255)};
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      uint8_t* t = &rgba.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
      const bool dark = ((x / 3) + (y / 3)) % 2 == 0;
      t[0] = dark ? 3 : 120;
      t[1] = t[2] = dark ? 0 : 118;
    }
  }
  ce::EnhanceOptions o;
  o.scale = 2;
  const ce::Enhanced e = ce::enhance_texture("grain", ce::Material::metal, rgba, {}, o);
  int specks = 0;
  for (size_t i = 0; i < e.albedo.rgba.size(); i += 4) {
    const int r = e.albedo.rgba[i], g = e.albedo.rgba[i + 1], b = e.albedo.rgba[i + 2];
    if (std::min({r, g, b}) < 10 && std::max({r, g, b}) - std::min({r, g, b}) > 24) specks++;
  }
  CHECK_MSG(specks == 0, std::to_string(specks) + " coloured specks");
}
