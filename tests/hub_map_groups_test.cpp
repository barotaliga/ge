// The Play page's maps in their groups, and what the page carries for its search.
//
// ge:summary Popular, built in and the rest in order; numbers in names; the search's markup
// ge:keywords hub map_groups map_name_before play-page search order
// ge:skill net
// ge:covers engine/hub/map_groups.cpp
#include "hub/map_groups.hpp"

#include "check.hpp"
#include "hub/map_tiles.hpp"

using namespace ge::hub;

namespace {

bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

using Names = std::vector<std::string>;

}  // namespace

TEST(maps_stand_once_in_the_first_group_that_has_them) {
  const Names held = {"100m", "dm1", "dm10", "dm2", "e1m1", "yard", "zoo"};
  const auto g = map_groups(held, {"yard", "lacking", "dm2", "yard"}, {"e1m1", "dm2", "dm1"});
  CHECK(g.size() == 3);
  CHECK(g[0].name == "Popular" && g[0].maps == (Names{"yard", "dm2"}));
  CHECK(g[1].name == "Built in" && g[1].maps == (Names{"e1m1", "dm1"}));
  CHECK(g[2].name == "More maps" && g[2].maps == (Names{"100m", "dm10", "zoo"}));
}

TEST(a_game_that_names_no_maps_has_one_list_without_a_heading) {
  const auto g = map_groups({"dm10", "dm2"}, {}, {});
  CHECK(g.size() == 1 && g[0].name.empty() && g[0].maps == (Names{"dm2", "dm10"}));
  CHECK(map_groups({}, {"dm2"}, {"dm4"}).empty());
  CHECK(map_groups({"dm2"}, {"dm2"}, {"dm4"}).size() == 1);  // no empty groups
}

TEST(numbers_in_names_are_counted) {
  CHECK(map_name_before("dm2", "dm10") && !map_name_before("dm10", "dm2"));
  CHECK(map_name_before("e1m8", "e2m1") && map_name_before("dm", "dm1"));
  CHECK(map_name_before("a99999999999999999998", "a99999999999999999999"));
  CHECK(!map_name_before("dm2", "dm2"));
  CHECK(map_name_before("dm01", "dm1") != map_name_before("dm1", "dm01"));
}

TEST(the_list_names_each_map_for_the_search) {
  int waiting = 0;
  CHECK(has(map_tiles(nullptr, {{"", "dm2", "/play/dm2"}}, waiting), "data-map=\"dm2\""));
  CHECK(has(map_search_field(), "type=\"search\"") && has(map_search_field(), " hidden>"));
  CHECK(has(map_list_open(true), "data-waiting") && !has(map_list_open(false), "data-waiting"));
  CHECK(has(map_list_shut(), "id=\"nomap\"") && has(map_list_shut(), ",10000);"));
}
