// A word finding names in four steps, the closest first: starts, contains, letters in order, help;
// and the drop-down console's list, hint and Tab over them.
//
// ge:summary Tests the console's name search and the list it fills under the input line
// ge:keywords test console find_names fuzzy search subsequence help_around suggestion tab
// ge:skill console testing
#include <string>
#include <vector>

#include "check.hpp"
#include "console/find_names.hpp"
#include "console/view.hpp"

using namespace ge::console;

namespace {

void add(Console& c, const char* name, const char* help) {
  c.cvars().add({.name = name, .fallback = "1", .help = help});
}

void breath_names(Console& c) {
  add(c, "s_swim", "How loud a swimmer is. The last gasps of BREATH are never quieter.");
  add(c, "b_real_thing", "Nothing.");
  add(c, "r_breath", "Breath, drawn.");
  add(c, "breath_size", "Breath, sized.");
  add(c, "r_heat", "Heat.");
  c.add_command("breathe", "breathe: Breath once.", [](Console&, const Args&) {});
  c.add_command("puff", "puff: One breath out.", [](Console&, const Args&) {});
  c.set_alias("mybreath", "breathe", false);
}

std::vector<std::string> names(const ConsoleView& v) {
  std::vector<std::string> out;
  for (const Suggestion& s : v.suggestions()) out.push_back(s.name);
  return out;
}

}  // namespace

TEST(a_name_is_found_at_its_closest_step) {
  CHECK(match_name("Breath_size", "", "breath") == FindStep::starts);
  CHECK(match_name("r_breath", "breath", "BREATH") == FindStep::contains);
  CHECK(match_name("b_real_thing", "breath", "breath") == FindStep::letters);
  CHECK(match_name("s_swim", "Out of Breath.", "breath") == FindStep::help);
  CHECK(match_name("r_heat", "Heat.", "breath") == FindStep::none);
  CHECK(match_name("htaerb", "", "breath") == FindStep::none);  // the letters, out of order
  CHECK(match_name("breath", "", "") == FindStep::none);
}

TEST(the_help_is_shown_from_the_sentence_that_says_the_word) {
  CHECK(help_around("How loud. The last breath out.", "BREATH") == "The last breath out.");
  CHECK(help_around("puff: One breath out.", "breath") == "One breath out.");
  const std::string far = help_around(
      "How much of the air a swimmer took down with them is left for one more breath.", "breath");
  CHECK_MSG(far == "...left for one more breath.", far);
  CHECK(help_around("Heat.", "breath").empty());
}

TEST(the_list_goes_from_the_closest_names_to_the_help) {
  Console c;
  ConsoleView v(c);
  breath_names(c);
  v.set_open(true);
  v.type("/breath");
  const std::vector<std::string> want = {"breathe",      "breath_size", "mybreath", "r_breath",
                                         "b_real_thing", "puff",        "s_swim"};
  CHECK(names(v) == want);
  CHECK(v.suggestions()[5].detail == "One breath out.");
  CHECK(v.suggestions()[6].note == "The last gasps of BREATH are never quieter.");
  c.execute("con_suggest 3");
  c.run();
  CHECK(names(v) == std::vector<std::string>({"breathe", "breath_size", "mybreath"}));
  c.execute("con_suggest 8");
  c.run();
  add(c, "cl_breath", "");  // a name that came while the word stands
  CHECK(v.suggestions()[3].name == "r_breath" && v.suggestions()[4].name == "cl_breath");
}

TEST(tab_goes_by_the_names_the_word_starts) {
  Console c;
  ConsoleView v(c);
  breath_names(c);
  v.set_open(true);
  v.type("/breath_");
  CHECK(v.hint() == "size");
  v.key(EditKey::tab);  // the one name it starts, whatever else it finds
  CHECK(v.input() == "/breath_size ");
  v.key(EditKey::escape);
  v.type("/real");
  CHECK(v.hint().empty() && v.selected() == -1);
  v.key(EditKey::tab);  // it starts none: into the list, and then the row taken
  CHECK(v.input() == "/real" && v.selected() == 0 && v.hint().empty());
  v.key(EditKey::tab);
  CHECK(v.input() == "/b_real_thing ");
}
