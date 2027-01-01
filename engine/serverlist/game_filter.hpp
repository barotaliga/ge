// A GAME'S OWN SERVER FILTERS, for any page that lists servers: the engine's JOIN A GAME
// (serverlist/server_browser.hpp) and a page a game draws by itself. A game names a word its
// servers answer with and the choices of which value hides a server (`GameFilter`); a page keeps
// them in a `FilterSet`, which knows the choice in force, steps it, says it and takes the rows it
// hides out. A page given none has none: no game's list changes until its game hands filters in.
//
//   FilterSet marks;
//   marks.filters = the_games_own;                  // once, when the page is given its game
//   server_list_view(list, filter, sort, rows);
//   marks.drop_hidden(list, console, rows);         // then count the hidden, then draw
//   marks.step(index, console);                     // its key or its box pressed
//   marks.words(index, console)                     // "" while every server shows
//
// ge:summary A game's own server filters, shared by every page that lists servers
// ge:keywords server-browser game-filter filter-set filter-choice filter-setting server-marks
// ge:keywords drop_hidden join-a-game shared-filters
// ge:skill net ui
// ge:test tests/serverlist_game_filter_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "net/server_list.hpp"

namespace ge::serverlist {

// One choice of a game's filter: with the filter's setting at `at`, a server whose word is `value`
// (any case) is hidden, or with `all_but` every server whose word is anything else. `words` is what
// the page says while it is in force ("NO FRIENDLY FIRE").
struct FilterChoice {
  int32_t at{1};
  std::string words;
  std::string value{"0"};
  bool all_but{false};
};

// A filter of the game's own, on the info word `key` its servers answer with; a server that does
// not send the word is taken to say `unsaid`. The player's choice is the game's setting `setting`
// (registered by the game; "" or a console without it: the page remembers). A press steps through
// `choices` in order, then back to `all`, at which every server shows, as at a value no choice has.
//
//   {"FRIENDLY FIRE", "cl_list_ff", "ff", {{1, "NO FRIENDLY FIRE", "0", true},
//                                         {2, "FRIENDLY FIRE ONLY", "0"}}}
struct GameFilter {
  std::string name;
  std::string setting;
  std::string key;
  std::vector<FilterChoice> choices;
  int32_t all{0};
  std::string unsaid{"0"};
};

// A page's filters and the choices no console keeps. `con` may be null everywhere; an `index` past
// the filters steps nothing and says "".
struct FilterSet {
  std::vector<GameFilter> filters;      // shown in this order, pressed by the keys 1 to 9
  std::map<std::string, int32_t> kept;  // a filter's value where no console has its setting

  // The choice in force at `index`; null while every server shows.
  const FilterChoice* choice(int index, const console::Console* con) const;
  // The words of the choice in force; "" while every server shows.
  std::string words(int index, const console::Console* con) const;
  // One press: the next choice (`way` -1: the one before), written to the setting.
  void step(int index, console::Console* con, int way = 1);
  // The choice whose words are `words` (any case), or every server for "" and "all"; false when it
  // has no such choice.
  bool set(int index, console::Console* con, std::string_view words);
  // The servers known by an answer (this one or a kept one) the choices in force hide taken out of
  // `rows` (indices of list.entries).
  void drop_hidden(const net::ServerList& list, const console::Console* con,
                   std::vector<int>& rows) const;

 private:
  void keep(const GameFilter& f, console::Console* con, int32_t value);
};

}  // namespace ge::serverlist
