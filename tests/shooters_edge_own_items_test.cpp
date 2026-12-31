// Our own armour and health made the window's model kinds (client/world/world_models_items.cpp): a
// file one of ours stands in for becomes a kind with a mesh for each of the file's skins, all in
// one picture listed once for the whole group, standing where the game's own stands; no other file
// is touched.
//
// ge:summary Tests our own items as the window's kinds: a mesh a skin, one picture, the place
// ge:keywords test own-items own_item_kind own_item_morph cr_items vitals worn-picture mirror
// ge:skill render classic testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"

namespace cl = ge::classic;
namespace gr = ge::render;
namespace wm = shooters_edge::client::detail::world_models;
using shooters_edge::client::ModelKind;

namespace {

const cl::OwnItems* vitals() {
  std::string error;
  const cl::OwnItems* s = cl::own_items("se", &error);
  CHECK_MSG(s != nullptr, error);
  return s;
}

float lowest(const gr::MorphModel& m) {
  float low = 1e9f;
  for (size_t v = 1; v < m.positions[0].size(); v += 3) low = std::min(low, m.positions[0][v]);
  return low;
}

}  // namespace

TEST(three_armours_of_one_file_are_three_meshes_in_one_picture) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind k;
  CHECK(wm::own_item_kind(vitals(), "progs/armor.mdl", morphs, pictures, k));
  CHECK(k.is == ModelKind::Is::alias);
  CHECK(k.skins.first.size() == 3);
  CHECK(k.worn < k.first && k.worn_texels_m > 0);
  CHECK(morphs.size() == k.first + 3);
  CHECK(!morphs[k.worn].skin.marks.empty());
  CHECK(!k.q2_turns);
  // Three meshes, not one worn thrice.
  CHECK(morphs[k.first].indices != morphs[k.first + 2].indices);

  // The next item of the group wears the picture already listed.
  const size_t before = morphs.size();
  ModelKind shard;
  CHECK(wm::own_item_kind(vitals(), "models/items/armor/shard/tris.md2", morphs, pictures, shard));
  CHECK(shard.worn == k.worn && morphs.size() == before + 1);
}

TEST(health_wears_another_picture_and_some_of_it_glows) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind armour, health;
  CHECK(wm::own_item_kind(vitals(), "progs/armor.mdl", morphs, pictures, armour));
  CHECK(wm::own_item_kind(vitals(), "maps/b_bh100.bsp", morphs, pictures, health));
  CHECK(health.worn != armour.worn);
  const auto glows = [&](const ModelKind& k) {
    return std::ranges::find(morphs[k.worn].skin.marks, cl::kOwnGlow) !=
           morphs[k.worn].skin.marks.end();
  };
  CHECK(glows(health) && !glows(armour));
}

TEST(the_whole_picture_alone_has_its_surface) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind armour, health;
  CHECK(wm::own_item_kind(vitals(), "progs/armor.mdl", morphs, pictures, armour));
  CHECK(wm::own_item_kind(vitals(), "maps/b_bh100.bsp", morphs, pictures, health));
  for (const ModelKind* k : {&armour, &health}) {
    CHECK(k->worn_material);
    CHECK(!morphs[k->worn].skin.normal.rgba.empty() && !morphs[k->worn].skin.surface.rgba.empty());
    // Its smaller copies are the classic looks', flat as those draw them.
    CHECK(!morphs[k->worn + 1].skin.has_material());
  }
}

TEST(an_item_stands_where_the_game_stands_its_own) {
  // Quake's armour from the floor up, Quake II's 11 units under the point it is placed by.
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind q1, q2;
  CHECK(wm::own_item_kind(vitals(), "progs/armor.mdl", morphs, pictures, q1));
  CHECK(wm::own_item_kind(vitals(), "models/items/armor/shard/tris.md2", morphs, pictures, q2));
  constexpr float kUnit = 0.025f;
  CHECK_MSG(std::abs(lowest(morphs[q1.first])) < kUnit, std::to_string(lowest(morphs[q1.first])));
  CHECK_MSG(std::abs(lowest(morphs[q2.first]) + 11 * kUnit) < kUnit,
            std::to_string(lowest(morphs[q2.first])));
}

TEST(a_power_of_quakes_turns_a_hand_over_the_floor) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind damage, ward, armour;
  CHECK(wm::own_item_kind(vitals(), "progs/quaddama.mdl", morphs, pictures, damage));
  CHECK(wm::own_item_kind(vitals(), "progs/invulner.mdl", morphs, pictures, ward));
  CHECK(wm::own_item_kind(vitals(), "progs/armor.mdl", morphs, pictures, armour));
  CHECK(damage.spin && ward.spin && !armour.spin);
  CHECK(damage.worn == ward.worn && damage.worn != armour.worn);
  constexpr float kUnit = 0.025f;
  CHECK_MSG(std::abs(lowest(morphs[damage.first]) + 20 * kUnit) < kUnit,
            std::to_string(lowest(morphs[damage.first])));
}

TEST(health_is_found_in_a_dark_corner_as_the_games_box_is) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind box, armour;
  CHECK(wm::own_item_kind(vitals(), "maps/b_bh25.bsp", morphs, pictures, box));
  CHECK(wm::own_item_kind(vitals(), "progs/armor.mdl", morphs, pictures, armour));
  CHECK(box.least_light > 0 && armour.least_light == 0);  // the game's armour has no light either
}

TEST(the_games_own_are_left_alone) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind k;
  CHECK(!wm::own_item_kind(nullptr, "progs/armor.mdl", morphs, pictures, k));
  CHECK(!wm::own_item_kind(vitals(), "progs/player.mdl", morphs, pictures, k));
  CHECK(morphs.empty() && k.is != ModelKind::Is::alias);
}

// Quake II's skins have no glowing colours, so its loader lights every skin whole: ours keep their
// ember (it showed as unlit glass there).
TEST(our_ember_glows_in_a_game_whose_own_skins_do_not) {
  std::vector<gr::MorphModel> morphs;
  std::vector<uint32_t> pictures;
  ModelKind k;
  CHECK(wm::own_item_kind(vitals(), "models/items/mega_h/tris.md2", morphs, pictures, k));
  const auto glowing = [](const gr::MorphModel& m) {
    return std::count(m.skin.marks.begin(), m.skin.marks.end(), gr::kMarkGlow);
  };
  const auto before = glowing(morphs[k.worn]);
  CHECK(before > 0);
  gr::MorphModel& theirs = morphs.emplace_back();  // a game's own model, its skin in it
  theirs.positions.push_back({0, 0, 0});
  theirs.skin = morphs[k.worn].skin;
  wm::plain_game_skins(morphs);
  CHECK(glowing(morphs[k.worn]) == before);
  CHECK(glowing(morphs.back()) == 0);
}
