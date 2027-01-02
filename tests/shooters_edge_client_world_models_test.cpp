// Tests: the modern look's light on a brush item (Quake's health and ammo boxes) is never under
// the classic look's own light, so a box in a dark corner does not go black at r_quality 1-10,
// and one in a bright place keeps the light it stands in (client/world/world_models.hpp); and our
// own pictures give way to the players' own figures where one atlas cannot hold them all.
//
// ge:summary Tests: a brush item in the modern look is lit at least by its own map's light
// ge:keywords test brush-item own-light health-box modern-look model-light lift_to_own_light
// ge:keywords fit_atlas skin-atlas own-pictures halved
// ge:skill render testing
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "render/morph.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::render;
namespace wm = shooters_edge::client::detail::world_models;

TEST(a_brush_item_in_a_dark_corner_is_lifted_to_its_own_light) {
  ge::render::MorphDraw g;
  for (int c = 0; c < 3; c++) g.ambient[c] = 0.03f, g.shade[c] = 0.024f;  // 0.04 of the floor's
  const float own[3] = {0.8f, 0.8f, 0.8f};
  cl::lift_to_own_light(g, own);
  for (int c = 0; c < 3; c++) {
    CHECK(std::abs((g.ambient[c] + g.shade[c]) - (0.8f)) < 1e-5);  // its brightest face
    CHECK(std::abs((g.shade[c] / g.ambient[c]) - (0.8f)) < 1e-5);  // the form kept
  }
}

TEST(a_brush_item_in_the_dark_takes_its_own_light_whole) {
  ge::render::MorphDraw g;
  for (int c = 0; c < 3; c++) g.ambient[c] = 0, g.shade[c] = 0;
  const float own[3] = {0.5f, 0.4f, 0.3f};
  cl::lift_to_own_light(g, own);
  for (int c = 0; c < 3; c++) {
    CHECK(g.ambient[c] > 0);
    CHECK(g.shade[c] > 0);
  }
}

TEST(a_brush_item_in_a_bright_place_keeps_the_light_it_stands_in) {
  ge::render::MorphDraw g;
  for (int c = 0; c < 3; c++) g.ambient[c] = 1.5f, g.shade[c] = 1.2f;
  const float own[3] = {0.8f, 0.8f, 0.8f};
  cl::lift_to_own_light(g, own);
  for (int c = 0; c < 3; c++) {
    CHECK(std::abs((g.ambient[c]) - (1.5f)) < 1e-6);
    CHECK(std::abs((g.shade[c]) - (1.2f)) < 1e-6);
  }
}

// Our own pictures and the players' own figures share one atlas: ours, the largest first, are drawn
// from their half-size copies while they do not all go in, once each, and once more when asked.
TEST(our_own_pictures_are_halved_until_every_skin_fits) {
  std::vector<ge::render::MorphModel> morphs;
  const auto add = [&](uint32_t side, uint8_t colour) {
    ge::render::MorphSkin& s = morphs.emplace_back().skin;
    s.width = s.height = side;
    s.rgba.assign(size_t{4} * side * side, colour);
    return static_cast<uint32_t>(morphs.size() - 1);
  };
  const auto sheet = [&](uint32_t side) {
    const uint32_t at = add(side, 1);
    add(side / 2, 2);
    add(side / 4, 3);
    return at;
  };
  const uint32_t sheets[] = {sheet(1024), sheet(2048)};
  CHECK(wm::fit_atlas(morphs, sheets));
  CHECK(morphs[sheets[1]].skin.width == 2048u);  // with room for all they stay whole
  CHECK(wm::sheet_halvings(morphs, sheets[1]) == 0u);
  for (int i = 0; i < 8; i++) add(1000, 4);  // the players' own
  CHECK(wm::fit_atlas(morphs, sheets));
  CHECK(morphs[sheets[0]].skin.width == 1024u);
  CHECK(morphs[sheets[1]].skin.width == 1024u);
  CHECK(int{morphs[sheets[1]].skin.rgba[0]} == 2);
  CHECK(morphs[sheets[1]].skin.rgba.size() == size_t{4} * 1024 * 1024);
  CHECK(morphs[sheets[1] + 1].skin.width == 1u);  // the copy it took holds no room of its own
  CHECK(wm::sheet_halvings(morphs, sheets[1]) == 1u);
  for (int i = 0; i < 6; i++) add(1000, 4);
  CHECK(!wm::fit_atlas(morphs, sheets));  // halved once each and no further unless asked
  CHECK(morphs[sheets[0]].skin.width == 512u);
  CHECK(morphs[sheets[1]].skin.width == 1024u);
  CHECK(wm::fit_atlas(morphs, sheets, 2));
  CHECK(morphs[sheets[1]].skin.width == 512u);
  CHECK(int{morphs[sheets[1]].skin.rgba[0]} == 3);
  CHECK(wm::sheet_halvings(morphs, sheets[1]) == 2u);
  for (int i = 0; i < 16; i++) add(1000, 4);
  CHECK(!wm::fit_atlas(morphs, sheets, 2));  // full of the game's: the caller leaves one out
}

// Another game's people have one picture each and none of the played game's to go back to: when
// the atlas is full the largest of them is halved, holes and all, and none is left white.
TEST(a_borrowed_figures_only_picture_is_made_smaller_and_never_dropped) {
  std::vector<ge::render::MorphModel> morphs;
  std::vector<uint32_t> only;
  for (int i = 0; i < 20; i++) {
    ge::render::MorphSkin& s = morphs.emplace_back().skin;
    s.width = s.height = 1000;
    s.rgba.assign(size_t{4} * 1000 * 1000, uint8_t(100));
    s.marks.assign(size_t{1000} * 1000, ge::render::kMarkPlain);
    for (const size_t t : {0, 1, 1000}) s.marks[t] = ge::render::kMarkHole, s.rgba[t * 4] = 0;
    if (i < 8) only.push_back(uint32_t(i));
  }
  CHECK(!wm::fit_atlas(morphs, {}));
  CHECK(wm::fit_full_colour(morphs, {}, only));
  int halved = 0;
  for (size_t i = 0; i < morphs.size(); i++) {
    const ge::render::MorphSkin& s = morphs[i].skin;
    CHECK(s.width == 1000 || (s.width == 500 && i < 8));
    if (s.width != 500) continue;
    halved++;
    CHECK(s.rgba.size() == size_t{4} * 500 * 500 && s.marks.size() == size_t{500} * 500);
    CHECK(s.marks[0] == ge::render::kMarkHole && s.marks[1] == ge::render::kMarkPlain);
    CHECK(int{s.rgba[0]} == 100 && int{s.rgba[4]} == 100);  // the holes' colour does not bleed in
  }
  CHECK(halved > 0 && halved <= 8);
  CHECK(!wm::fit_full_colour(morphs, {}, {}) == !wm::fit_atlas(morphs, {}));
}

TEST(models_past_the_gpus_room_are_left_out_and_no_more_than_needed) {
  std::vector<gr::MorphModel> morphs;
  for (const size_t frames : {10, 40, 25, 5}) {  // of 4 vertices, 64 bytes a frame
    gr::MorphModel& mm = morphs.emplace_back();
    mm.positions.assign(frames, std::vector<float>(12));
  }
  CHECK(wm::past_room(morphs, 80 * uint64_t{64}, 4).empty());
  CHECK(wm::past_room(morphs, 60 * uint64_t{64}, 4) == std::vector<uint32_t>{2});
  CHECK((wm::past_room(morphs, 20 * uint64_t{64}, 4) == std::vector<uint32_t>{1, 2}));
  CHECK(wm::past_room(morphs, 60 * uint64_t{64}, 2) ==
        std::vector<uint32_t>{1});  // the rest are spare
  CHECK((wm::past_room(morphs, 0, 2) == std::vector<uint32_t>{1, 0}));
}
