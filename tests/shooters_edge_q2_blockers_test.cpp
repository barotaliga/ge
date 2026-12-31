// Tests: the kept list of what can stop a Quake II trace (q2_blockers.hpp): made in the map's
// order, out of date the moment a field it reads changes anywhere or the entities move, and made
// again by the next call.
//
// ge:summary Tests: Quake II's blocker list, what makes it stale and what does not
// ge:keywords test q2 blockers blocker-list stale block-changes
// ge:skill shooter testing
// ge:test tests/shooters_edge_q2_blockers_test.cpp
#include "shooters_edge/games/q2/server/q2_blockers.hpp"

#include <memory>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

using shooters_edge::server::blockers_current;
using shooters_edge::server::list_blockers;
using shooters_edge::server::next_item;
using shooters_edge::server::Q2Server;
using shooters_edge::server::roster;

TEST(the_list_holds_what_can_stop_a_trace_in_the_maps_order) {
  const auto s = std::make_unique<Q2Server>();
  s->entities.resize(6);
  s->entities[4].solid = true;
  s->entities[1].box = true;
  s->entities[3].pad = 2;
  s->entities[5].solid = true;
  s->entities[5].gone = true;
  list_blockers(*s);
  CHECK(blockers_current(*s));
  CHECK(s->blockers.list == (std::vector<int32_t>{1, 3, 4}));
}

TEST(a_change_makes_the_list_stale_and_a_write_of_the_same_value_does_not) {
  const auto s = std::make_unique<Q2Server>();
  s->entities.resize(4);
  s->entities[2].box = true;
  list_blockers(*s);
  s->entities[2].box = true;
  s->entities[2].origin = {1, 2, 3};
  s->entities[0].hidden = true;
  CHECK(blockers_current(*s));
  s->entities[0].solid = true;
  CHECK(!blockers_current(*s));
  list_blockers(*s);
  CHECK(s->blockers.list == (std::vector<int32_t>{0, 2}));
  s->entities[2].gone = true;
  list_blockers(*s);
  CHECK(s->blockers.list == (std::vector<int32_t>{0}));
}

TEST(entities_added_or_replaced_make_the_list_stale) {
  const auto s = std::make_unique<Q2Server>();
  s->entities.resize(3);
  s->entities[1].solid = true;
  list_blockers(*s);
  s->entities.resize(40);
  CHECK(!blockers_current(*s));
  list_blockers(*s);
  auto other = s->entities;
  other[7].box = true;
  s->entities[7] = other[7];
  CHECK(!blockers_current(*s));
  list_blockers(*s);
  CHECK(s->blockers.list == (std::vector<int32_t>{1, 7}));
}

TEST(the_lists_by_kind_follow_a_name_an_item_and_a_team) {
  const auto s = std::make_unique<Q2Server>();
  s->entities.resize(5);
  s->entities[1].item = 3;
  s->entities[2].classname = "trigger_hurt";
  s->entities[3].model = "*4";
  s->entities[4].classname = "misc_explobox";
  CHECK(roster(*s).items == (std::vector<int32_t>{1}));
  CHECK(roster(*s).hurts == (std::vector<int32_t>{2}));
  CHECK(roster(*s).brushes == (std::vector<int32_t>{3}));
  CHECK(roster(*s).drawn == (std::vector<int32_t>{4}));
  CHECK(roster(*s).teamed.empty());
  s->entities[3].team_master = 3;
  s->entities[2].classname = "target_orb";
  CHECK(roster(*s).teamed == (std::vector<int32_t>{3}));
  CHECK(roster(*s).hurts.empty());
  CHECK(roster(*s).packs == (std::vector<int32_t>{2}));
}

TEST(a_walk_of_the_items_meets_one_added_on_the_way) {
  const auto s = std::make_unique<Q2Server>();
  s->entities.resize(4);
  s->entities[2].item = 0;
  CHECK(next_item(*s, 0) == 2);
  s->entities.emplace_back().item = 1;
  CHECK(next_item(*s, 3) == 4);
  CHECK(next_item(*s, 5) == -1);
}
