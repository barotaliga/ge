// When Quake's eight held weapons give way to ours (`cr_items se`), and when not.
//
// ge:summary Our own held weapons take the place of Quake's eight, never of a mission pack's set
// ge:keywords own-held own_held_asked cr_items forge held-set mission-pack
// ge:skill classic held-weapons
#include "shooters_edge/client/own_held.hpp"

#include <iterator>
#include <vector>

#include "check.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/client/qw_adapter.hpp"
#endif
#include "shooters_edge/view/weapons.hpp"

namespace cl = shooters_edge::client;
namespace view = shooters_edge::view;

#if SE_BUILT_Q1  // the eight are Quake's
namespace {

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
  CHECK(cl::own_held_asked(true, cl::qw_adapter(), set));
  CHECK(!cl::own_held_asked(false, cl::qw_adapter(), set));
}

TEST(another_games_rules_and_a_packs_own_guns_keep_theirs) {
  auto set = quake_set();
  auto row = *cl::qw_adapter().game;
  row.id = "q2";
  cl::GameAdapter other = cl::qw_adapter();
  other.game = &row;
  CHECK(!cl::own_held_asked(true, other, set));  // another game's rules
  set.back().indices = {7, 8, 9};                // a mission pack's own gun in its place
  CHECK(!cl::own_held_asked(true, cl::qw_adapter(), set));
  set.resize(3);
  CHECK(!cl::own_held_asked(true, cl::qw_adapter(), set));
}
#endif
