// SHORT NAMES: a tag of the player's list is cut from a name's front (the longest that fits, any
// case, gold letters as plain), a team's shared front is cut back to its last mark, and no cut
// leaves a name empty.
//
// ge:summary Tests: clan tags cut from names by the player's list and by a team's shared front
// ge:keywords test short-names short_name clan-tag prefix team-tag
// ge:skill classic testing
#include <array>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/short_names.hpp"

namespace gc = ge::classic;

TEST(a_listed_tag_is_cut_from_the_front) {
  CHECK(gc::short_name("[sa]razor", "[sa]") == "razor");
  CHECK(gc::short_name("[SA]razor", "koff. [sa]") == "razor");
  CHECK(gc::short_name("koff. bps", "koff.") == "bps");  // and the spaces after it
  CHECK(gc::short_name("razor[sa]", "[sa]") == "razor[sa]");
  CHECK(gc::short_name("razor", "") == "razor");
  // The longest that fits.
  CHECK(gc::short_name("sa.razor", "sa sa.") == "razor");
  // Never an empty name.
  CHECK(gc::short_name("[sa]", "[sa]") == "[sa]");
}

TEST(gold_letters_and_brackets_read_as_plain) {
  // The font's gold half is the plain letter with its top bit set; 16 and 17 its brackets.
  const std::string gold = {
      '\x10', static_cast<char>('s' | 0x80), static_cast<char>('a' | 0x80), '\x11', 'r', 'a', 'z'};
  CHECK(gc::short_name(gold, "[sa]") == "raz");
}

TEST(a_teams_shared_front_is_its_tag) {
  // The third of team sa does not wear the tag: he keeps his name, the others lose theirs.
  const std::array<std::string, 7> names = {"[sa]razor", "[sa]bps", "koff.milton", "koff.mille",
                                            "",          "lone",    "guest"};
  const std::array<std::string, 7> teams = {"sa", "sa", "koff", "koff", "", "x", "sa"};
  std::array<std::string, 7> out;
  gc::short_names(names, teams, {.prefixes = "", .team_tags = true}, out);
  CHECK(out[0] == "razor" && out[1] == "bps");
  // "koff.mi" is shared, but the tag ends at its mark.
  CHECK(out[2] == "milton" && out[3] == "mille");
  CHECK(out[4].empty());
  CHECK(out[5] == "lone" && out[6] == "guest");
  // Off: the names as they are.
  gc::short_names(names, teams, {}, out);
  CHECK(out[0] == "[sa]razor" && out[2] == "koff.milton");
}

TEST(a_front_that_ends_inside_a_word_is_no_tag) {
  const std::array<std::string, 3> names = {"razor", "raven", "ra"};
  const std::array<std::string, 3> teams = {"red", "red", "red"};
  std::array<std::string, 3> out;
  gc::short_names(names, teams, {.prefixes = "", .team_tags = true}, out);
  CHECK(out[0] == "razor" && out[1] == "raven" && out[2] == "ra");
}

TEST(players_of_no_team_and_other_teams_do_not_share) {
  const std::array<std::string, 4> names = {"[sa]razor", "[sa]bps", "x.one", "x.two"};
  const std::array<std::string, 4> teams = {"red", "blue", "", ""};
  std::array<std::string, 4> out;
  gc::short_names(names, teams, {.prefixes = "x.", .team_tags = true}, out);
  CHECK(out[0] == "[sa]razor" && out[1] == "[sa]bps");
  CHECK(out[2] == "one" && out[3] == "two");  // the list needs no team
}

TEST(a_names_colour_marks_are_left_out) {
  const std::array<std::string, 2> names = {"^2F^7red^2o", "a^^b"};
  const std::array<std::string, 2> teams = {};
  std::array<std::string, 2> out;
  gc::short_names(names, teams, {}, out);
  CHECK(out[0] == "Fredo");
  CHECK(out[1] == "a^b");
}
