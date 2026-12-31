// engine/serverlist/game_filter.hpp by itself, as a page of a game's own uses it: with no console
// the set remembers the choice, with one the game's setting is it, only answered servers are
// hidden, and a set with no filters changes nothing.
//
// ge:summary Test: a game's own server filters on any page's rows, with and without a console
// ge:keywords test server-browser game-filter filter-set drop_hidden filter-setting
// ge:skill net ui testing
#include "serverlist/game_filter.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge;
using serverlist::FilterSet;

namespace {

// Three servers: one says yes, one says nothing, one has not answered.
net::ServerList three() {
  net::ServerList l;
  l.entries.resize(3);
  l.entries[0].answered = l.entries[1].answered = true;
  l.entries[0].info.keys = {{"rule", "YES"}};
  return l;
}

FilterSet one_filter() {
  FilterSet set;
  set.filters = {{"RULE", "cl_rule", "rule", {{1, "WITH", "yes", true}, {2, "WITHOUT", "yes"}}}};
  return set;
}

std::vector<int> left(const FilterSet& set, const console::Console* con) {
  std::vector<int> rows{2, 1, 0};
  set.drop_hidden(three(), con, rows);
  return rows;
}

}  // namespace

TEST(a_filter_set_remembers_where_no_console_does) {
  FilterSet set = one_filter();
  CHECK(left(set, nullptr) == (std::vector<int>{2, 1, 0}) && set.words(0, nullptr).empty());
  set.step(0, nullptr);
  CHECK(left(set, nullptr) == (std::vector<int>{2, 0}) && set.words(0, nullptr) == "WITH");
  set.step(0, nullptr);
  CHECK(left(set, nullptr) == (std::vector<int>{2, 1}) && set.words(0, nullptr) == "WITHOUT");
  set.step(0, nullptr);
  CHECK(left(set, nullptr).size() == 3);
}

TEST(a_filter_set_reads_and_writes_the_games_setting) {
  console::Console con;
  con.cvars().add(
      console::CvarSpec{.name = "cl_rule", .fallback = "2", .kind = console::CvarKind::integer});
  FilterSet set = one_filter();
  CHECK(set.words(0, &con) == "WITHOUT");
  set.step(0, &con);  // past the last choice: every server
  CHECK(con.cvars().find("cl_rule")->number == 0 && set.kept.empty());
}

TEST(an_empty_filter_set_changes_nothing) {
  FilterSet none;
  none.step(0, nullptr);
  CHECK(left(none, nullptr).size() == 3 && none.words(0, nullptr).empty());
}
