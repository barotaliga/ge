// When Quake's eight held weapons give way to ours (`cr_items se`), and when not.
//
// ge:summary Our own held weapons take the place of a game's and of its mission packs', by place
// ge:keywords own-held own_held_asked cr_items forge held-set mission-pack
// ge:skill classic held-weapons
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/held/own_held.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/held_run.hpp"
#include "shooters_edge/view/skins.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace cl = shooters_edge::client;
namespace view = shooters_edge::view;

namespace {

// A window playing the game `id`: all the question reads of it.
struct Window {
  explicit Window(const char* id) {
    row.id = id;
    game.game = &row;
  }
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;
  shooters_edge::profiles::GameProfile row;
  cl::GameAdapter game;
};

// Quake's set as its adapter gives it: the eight, then each mission pack weapon's place filled
// with the one of the eight that stands in for it.
std::vector<ge::viewmodel::HeldModel> quake_set() {
  std::vector<ge::viewmodel::HeldModel> set(static_cast<size_t>(view::kWeapons));
  for (size_t i = 0; i < set.size(); ++i) set[i].indices = {static_cast<uint32_t>(i), 1, 2};
  for (const view::Weapon kind : view::kPackKinds) set.push_back(set[static_cast<size_t>(kind)]);
  return set;
}

}  // namespace

TEST(ours_are_held_for_quakes_eight_when_asked_for) {
  const auto set = quake_set();
  const Window quake("q1");
  CHECK(cl::own_held_asked(true, quake.game, set));
  CHECK(!cl::own_held_asked(false, quake.game, set));
}

TEST(another_games_rules_and_a_set_cut_short_keep_theirs) {
  auto set = quake_set();
  const Window quake("q1"), other("doom");
  CHECK(!cl::own_held_asked(true, other.game, set));  // another game's rules
  set.resize(3);
  CHECK(!cl::own_held_asked(true, quake.game, set));
}

// Quake's packs' guns: what one of ours of the eight is already is held as that one, and the three
// that are kinds of their own have a place each, filled only when the pack that has them plays.
TEST(quakes_packs_guns_are_held_as_ours) {
  auto set = quake_set();
  CHECK(cl::own_looks("q1", set).size() == static_cast<size_t>(view::kWeapons));
  for (size_t k = 0; k < 3; k++) set[static_cast<size_t>(view::kWeapons) + k].indices = {7, 8, 9};
  const std::vector<const view::WeaponLook*> looks = cl::own_looks("q1", set, true);
  CHECK(looks.size() == static_cast<size_t>(view::kWeapons) + 3);
  for (const view::WeaponLook* look : looks) CHECK(look != nullptr);
  for (size_t k = 0; k < std::size(view::kPackKinds); k++) {
    const int place = cl::own_pack_place(k, looks.size());
    CHECK(place == (k < 3 ? view::kWeapons + int(k) : int(view::kPackKinds[k])));
  }
  // With the eight alone (the pack is not played), a pack's gun is the nearest of them.
  CHECK(cl::own_pack_place(0, size_t(view::kWeapons)) == int(view::kPackKinds[0]));
  CHECK(cl::own_pack_place(std::size(view::kPackKinds), looks.size()) == -1);
}

// Our grapple has a place in every game's set while the match has one, past the packs' in Quake's.
TEST(the_grapple_is_held_where_the_match_has_one) {
  const auto set = quake_set();
  const view::WeaponLook* grapple = view::look_named(view::kGrapple);
  CHECK(grapple != nullptr);
  std::vector<const view::WeaponLook*> looks = cl::own_looks("q1", set, false, true);
  CHECK(looks.size() == static_cast<size_t>(view::kWeapons) + 1 && looks.back() == grapple);
  // It is no pack's gun's place.
  CHECK(cl::own_pack_place(0, looks.size()) == int(view::kPackKinds[0]));
  looks = cl::own_looks("q3", {}, true, true);
  CHECK(!looks.empty() && looks.back() == grapple);
  looks = cl::own_looks("rtcw", {}, true, true);
  CHECK(!looks.empty() && looks.back() == grapple);
  // Quake II's, which its capture the flag numbers, stays in that place in any match.
  looks = cl::own_looks("q2", std::vector<ge::viewmodel::HeldModel>(11), false, true);
  CHECK(looks.size() == std::size(ge::classic::kOwnInQ2) + std::size(ge::classic::kOwnInQ2Packs));
  CHECK(!looks.empty() && looks.back() == grapple);
}

// Quake II has eleven weapons and one of ours for each: a set of its own is taken whole.
TEST(quake_iis_set_is_ours_when_it_has_all_its_places) {
  const Window q2("q2");
  CHECK(cl::own_held_asked(true, q2.game, std::vector<ge::viewmodel::HeldModel>(11)));
  CHECK(!cl::own_held_asked(false, q2.game, std::vector<ge::viewmodel::HeldModel>(11)));
  CHECK(!cl::own_held_asked(true, q2.game, std::vector<ge::viewmodel::HeldModel>(6)));
}

// Quake III Arena's own drawer holds its weapons, so its window has no held set: ours are then
// held when asked for, and a set someone gave it is left alone.
TEST(quake_iiis_window_holds_ours_when_it_has_no_set_of_its_own) {
  const Window q3("q3");
  CHECK(cl::own_held_asked(true, q3.game, {}));
  CHECK(!cl::own_held_asked(false, q3.game, {}));
  const std::vector<ge::viewmodel::HeldModel> given(1);
  CHECK(!cl::own_held_asked(true, q3.game, given));
}

// Return to Castle Wolfenstein has sixteen places, each a weapon of ours of its own.
TEST(return_to_castle_wolfensteins_window_holds_sixteen_of_ours) {
  const Window rtcw("rtcw");
  CHECK(cl::own_held_asked(true, rtcw.game, {}));
  CHECK(!cl::own_held_asked(false, rtcw.game, {}));
  std::vector<const view::WeaponLook*> looks = cl::own_looks("rtcw");
  CHECK(looks.size() == std::size(ge::classic::kOwnInRtcw));
  std::sort(looks.begin(), looks.end());
  CHECK(!looks.empty() && looks.front() != nullptr);
  CHECK(std::adjacent_find(looks.begin(), looks.end()) == looks.end());
}

// Every game's set of ours is on disk, a weapon a place, and goes to the graphics card whole: its
// frames in one storage buffer, its skins in one atlas.
TEST(each_games_set_of_ours_reads_and_fits_the_graphics_card) {
  for (const auto& [game, places] :
       {std::pair{"q2", 11}, std::pair{"q3", 9}, std::pair{"rtcw", 16}}) {
    const std::vector<const view::WeaponLook*> looks = cl::own_looks(game);
    CHECK_MSG(looks.size() == static_cast<size_t>(places), game);
    if (std::find(looks.begin(), looks.end(), nullptr) != looks.end()) {
      CHECK_MSG(false, std::string(game) + ": a place names no look of ours");
      continue;
    }
    std::vector<ge::viewmodel::HeldModel> set;
    std::string error;
    CHECK_MSG(view::load_weapon_models(
                  std::string(GE_SOURCE_DIR) + "/games/shooters_edge/content/models/view", looks,
                  set, &error),
              error);
    CHECK_MSG(set.size() == looks.size(), game);
    view::fit_poses(set);
    size_t frames = 0;
    int64_t skins = 0;
    for (const ge::viewmodel::HeldModel& m : set) {
      for (const auto& f : m.frames) frames += f.positions.size() / 3 * view::kPoseVertexBytes;
      skins += int64_t{m.skin.image.width} * m.skin.image.height;
    }
    CHECK_MSG(frames <= view::kSetBytes, std::string(game) + ": " + std::to_string(frames));
    CHECK_MSG(skins <= int64_t{view::kHeldAtlasPx} * view::kHeldAtlasPx, game);
  }
}
