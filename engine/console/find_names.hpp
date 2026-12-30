// Every name of a console found by a word, the closest matches first: what the list under the
// input line shows while a name is typed, each wider step's names further down.
//
// ge:summary Console names found by a word in four steps: starts, contains, letters, help
// ge:keywords find_names fuzzy search subsequence contains help-text match_name help_around
// ge:keywords autocomplete suggestion
// ge:skill console
// ge:test tests/console_find_names_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::console {

class Console;

// How a word finds a name, the closest first. `letters`: the word's letters in the name in that
// order with anything between (`breath` in `b_real_thing`). `help`: the word in its help text.
enum class FindStep : uint8_t { starts, contains, letters, help, none };

// The closest step at which `word` finds `name` with the help text `help`, any case.
FindStep match_name(std::string_view name, std::string_view help, std::string_view word);

struct FoundName {
  std::string name;
  FindStep step = FindStep::none;
  bool synonym = false;  // a game's spelling of a setting or a command (Console's, Cvars')
};

// Every command, alias, function, cvar and shown synonym `word` finds, each once at its closest
// step: by step, then the shortest, then by name. A synonym is found by its name only (its help is
// its target's, which is listed itself). None for an empty word.
std::vector<FoundName> find_names(const Console& c, std::string_view word);

// The part of `help` that says `word`: from the start of its sentence, or from "..." and a few
// words before it when that is far; "" when the text has no such word.
std::string help_around(std::string_view help, std::string_view word);

}  // namespace ge::console
