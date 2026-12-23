// When Quake's eight held weapons give way to ours (`cr_items se`), and when not.
//
// ge:summary Our own held weapons take the place of Quake's eight, never of a mission pack's set
// ge:keywords own-held own_held_asked cr_items forge held-set mission-pack
// ge:skill classic held-weapons
#include "shooters_edge/client/own_held.hpp"

#include <iterator>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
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

TEST(another_games_rules_and_a_packs_own_guns_keep_theirs) {
  auto set = quake_set();
  const Window quake("q1"), other("doom");
  CHECK(!cl::own_held_asked(true, other.game, set));  // another game's rules
  set.back().indices = {7, 8, 9};                     // a mission pack's own gun in its place
  CHECK(!cl::own_held_asked(true, quake.game, set));
  set.resize(3);
  CHECK(!cl::own_held_asked(true, quake.game, set));
}

// Quake II keeps its set, ours in the four places that have one: it takes a set that holds those.
TEST(quake_iis_set_takes_ours_where_it_has_the_places) {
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
