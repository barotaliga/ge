// Our own armour, health and powers (games/shooters_edge/classic/own_items.hpp): the built set read
// from the content folder and held to what the games need of it: one of ours for each of theirs,
// standing where theirs stands, no bigger than its box, light enough to draw many of, and its glow
// marked on what heals and on nothing that is worn.
//
// ge:summary Tests our own armour, health and powers: every file, size, ground, triangles, glow
// ge:keywords test own-items cr_items vitals health armour shard stim mega pickup box glow
// ge:skill classic testing
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/classic/own_items.hpp"

namespace cl = ge::classic;
namespace mo = ge::morph;

namespace {

const cl::OwnItems& ours() {
  std::string error;
  const cl::OwnItems* s = cl::own_items("se", &error, true);  // with the mission packs' things
  CHECK_MSG(s != nullptr, error);
  static const cl::OwnItems none;
  return s != nullptr ? *s : none;
}

// Which game a file is of, by its folder and kind; what only one of two packs lays down, each
// apart.
std::string_view game_of(std::string_view path) {
  if (path == "models/items/quadfire/tris.md2") return "q2 first pack";
  if (path == "models/items/ddamage/tris.md2") return "q2 second pack";
  if (path.ends_with(".md2")) return "q2";
  if (path.ends_with(".md3")) return "q3";
  // Return to Castle Wolfenstein lays one ration in several looks, all ours by one item.
  if (path.ends_with(".mdc") && path.find("health_") != path.npos)
    return path.substr(path.find_last_of('/') + 1);
  if (path.ends_with(".mdc")) return "rtcw";
  return "q1";
}

double height(const cl::OwnItem& i) { return i.body.frames[0].max[2]; }

}  // namespace

TEST(two_pickups_of_one_game_never_share_an_item) {
  std::set<std::string> seen;
  for (const cl::OwnItemRow& row : cl::own_item_rows()) {
    CHECK_MSG(ours().find(row.item) != nullptr, std::string(row.item));
    const std::string one = std::string(game_of(row.path)) + " " + std::string(row.item);
    CHECK_MSG(seen.insert(one).second, one);
  }
}

// The helpers and traits of the packs are worn by nobody else, so they have pictures of their own,
// one a game: a window carries only what its game lays down.
TEST(a_packs_things_wear_their_own_pictures) {
  const auto picture = [](std::string_view name) {
    const cl::OwnItem* i = ours().find(name);
    CHECK_MSG(i != nullptr, std::string(name));
    return i != nullptr ? int(i->picture) : -1;
  };
  for (const std::string_view name : {"power_keg", "call_horn", "call_hawk", "call_hive"})
    CHECK_MSG(picture(name) == picture("power_double"), std::string(name));
  CHECK(picture("trait_scout") == picture("trait_feed"));
  CHECK(picture("trait_scout") != picture("power_double"));
  CHECK(picture("heal_bread") != picture("trait_scout"));
  CHECK(picture("power_double") != picture("power_damage"));
}

TEST(a_files_rows_are_its_skins_in_order) {
  const auto armour = cl::own_item_rows("progs/armor.mdl");
  CHECK(armour.size() == 3);
  for (size_t i = 0; i < armour.size(); i++) CHECK(armour[i].skin == int(i));
  CHECK(cl::own_item_rows("progs/player.mdl").empty());
  // One picture a file: a kind of the window's wears one.
  for (const cl::OwnItemRow& row : cl::own_item_rows()) {
    const cl::OwnItem* a = ours().find(row.item);
    const cl::OwnItem* b = ours().find(cl::own_item_rows(row.path).front().item);
    if (a != nullptr && b != nullptr) CHECK(a->picture == b->picture);
  }
}

TEST(an_item_stands_on_its_origin_inside_the_pickups_box) {
  for (const cl::OwnItem& i : ours().items) {
    const mo::Frame& f = i.body.frames[0];
    CHECK_MSG(std::fabs(f.min[2]) < 0.3f, i.name);  // on the ground
    // A pickup's box is 32 across: ours may be drawn a little past it.
    for (const size_t c : {size_t{0}, size_t{1}})
      CHECK_MSG(f.min[c] > -18.1 && f.max[c] < 18.1, i.name + " reaches out of its box");
    CHECK_MSG(height(i) > 5 && height(i) <= 38, i.name + " " + std::to_string(height(i)));
  }
}

TEST(more_health_and_more_armour_look_like_more) {
  const auto high = [](std::string_view name) {
    const cl::OwnItem* i = ours().find(name);
    return i != nullptr ? height(*i) : 0;
  };
  CHECK(high("health_shard") < high("health_medium"));
  CHECK(high("health_small") < high("health_medium"));
  CHECK(high("health_medium") < high("health_large"));
  CHECK(high("health_large") < high("health_mega"));
  CHECK(high("armour_shard") < high("armour_light"));
  CHECK(high("armour_medium") < high("armour_heavy"));
}

TEST(an_item_is_light_to_draw_and_its_mesh_is_whole) {
  for (const cl::OwnItem& i : ours().items) {
    const size_t triangles = i.body.indices.size() / 3;
    CHECK_MSG(triangles >= 500 && triangles <= 4000, i.name + " " + std::to_string(triangles));
    CHECK(i.body.st.size() == size_t{i.body.vertex_count()} * 2);
    CHECK(i.normals.size() == size_t{i.body.vertex_count()} * 3);
    CHECK_MSG(i.texels_a_metre > 170, i.name + " " + std::to_string(i.texels_a_metre));
    // Its triangles face out: seen from outside they run counter-clockwise, so the space they
    // close is over nothing.
    const std::vector<float>& p = i.body.frames[0].positions;
    double space = 0;
    for (size_t t = 0; t + 2 < i.body.indices.size(); t += 3) {
      const float* a = &p[size_t{i.body.indices[t]} * 3];
      const float* b = &p[size_t{i.body.indices[t + 1]} * 3];
      const float* c = &p[size_t{i.body.indices[t + 2]} * 3];
      space += double(a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) +
                      a[2] * (b[0] * c[1] - b[1] * c[0]));
    }
    CHECK_MSG(space > 0, i.name + " is inside out");
  }
}

TEST(what_heals_and_every_power_of_a_match_glows) {
  const auto lit = [](std::string_view name) {
    const cl::OwnItem* i = ours().find(name);
    if (i == nullptr) return int64_t{-1};
    const std::vector<uint8_t>& marks = ours().pictures[i->picture].whole.marks;
    return int64_t(std::count(marks.begin(), marks.end(), cl::kOwnGlow));
  };
  CHECK(lit("health_medium") > 1000);
  CHECK(lit("armour_medium") == 0);
  // The powers' two groups of pictures.
  CHECK(lit("power_damage") > 1000);
  CHECK(lit("power_haste") > 1000);
}

// What Quake and Quake II lay down is one group, so either carries one picture of powers.
TEST(the_powers_of_the_first_two_games_wear_one_picture) {
  const auto picture = [](std::string_view name) {
    const cl::OwnItem* i = ours().find(name);
    CHECK_MSG(i != nullptr, std::string(name));
    return i != nullptr ? int(i->picture) : -1;
  };
  for (const std::string_view name :
       {"power_ward", "power_veil", "power_suit", "power_breath", "power_hush"})
    CHECK_MSG(picture(name) == picture("power_damage"), std::string(name));
  for (const std::string_view name : {"power_regen", "power_flight", "carry_door", "carry_case"})
    CHECK_MSG(picture(name) == picture("power_haste"), std::string(name));
  CHECK(picture("power_haste") != picture("power_damage"));
}

TEST(a_power_and_the_gear_have_titles_and_turn_in_quake_alone) {
  for (const cl::OwnItem& i : ours().items) {
    const bool power = i.name.starts_with("power_") || i.name.starts_with("carry_") ||
                       i.name.starts_with("guard_") || i.name.starts_with("load_") ||
                       i.name.starts_with("trait_") || i.name.starts_with("call_") ||
                       i.name.starts_with("heal_");
    CHECK_MSG((cl::own_power(i.name) != nullptr) == power, i.name);
  }
  for (const cl::OwnItemRow& row : cl::own_item_rows())
    CHECK_MSG(row.turns == (row.set != "vitals" && row.path.ends_with(".mdl")),
              std::string(row.path));
}

TEST(a_set_that_is_not_there_is_refused_by_name) {
  std::string error;
  CHECK(cl::own_items("classic", &error) == nullptr && error.empty());
  CHECK(cl::own_items("../vitals", &error) == nullptr);
  CHECK_MSG(error.find("no item models named") != std::string::npos, error);
}
