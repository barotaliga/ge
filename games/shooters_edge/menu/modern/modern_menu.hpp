// THE MODERN MENU (`menu_modern 1`, docs/menu-modern.md): one tree of pages with the same names,
// values and settings in every game, drawn in the look the game's own pages have. `menu_modern 0`
// is the game's own menu.
//
// THE PIECES. The shared pages are written once (`*_rows()`, modern_rows.hpp). A game hands in a
// `ModernParts` (`MenuTable::modern`): rows of its own and where they stand, shared rows that do
// nothing in it, pages of its own menu that are part of the game and stay (its single-player
// levels, its bots, its hosting page), and the names of its weapon keys. `ModernMenu::build` puts
// them together as a `MenuTable` read over the game's (`MenuTable::over`), so everything the shell
// asks the game's table for (its look, its figures, its sounds) still answers.
//
// A ROW THE GAME LACKS IS NOT THERE: a row whose setting or command the console does not know is
// left out as the menu is built, instead of dimmed. `stale` says when that has changed.
//
// A page kept from the game's own menu keeps its rows' ids, order and lines; its words are written
// as this menu writes them (`title_words`, "MAX PLAYERS" to "Max Players"), or by the shared new
// name where there is one (`Players`).
//
// THE FOOT of every settings page: Search, Simple or Advanced (`menu_advanced`), Reset, Back.
// Search (`kSearchPage`) and Reset (`kResetPage`) are pages this keeps (`refresh`, `event`).
//
// ge:summary The modern menu put together for a game: shared pages, the game's parts, search, reset
// ge:keywords modern-menu menu_modern modern-parts shared-tree search-page reset-page title_words
// ge:keywords menu_advanced simple advanced
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp tests/shooters_edge_menu_search_test.cpp
#pragma once

#include <deque>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/modern/modern_parts.hpp"
#include "ui/menu_search.hpp"

namespace shooters_edge::menu {

namespace modern {

inline constexpr std::string_view kSearchPage = "search";
inline constexpr std::string_view kResetPage = "reset";

// Words as this menu writes them: each word's first letter large where the text is all in one case;
// short names (LAN, FPS, BFG) and words with both cases stay.
std::string title_words(std::string_view text);

// The rows a search for `text` shows, best first, at most `kMostHits`: the engine's order, but a
// row whose name or whose setting is exactly what was typed leads ("fov" is the view's, before the
// weapon's own; "r_gamma" the brightness).
inline constexpr size_t kMostHits = 12;
std::vector<ge::ui::MenuHit> find_rows(const ge::ui::Menu& menu, std::string_view text);

class ModernMenu {
 public:
  // Whether the console knows a row's setting or command; null: every row stands.
  using Known = std::function<bool(std::string_view)>;

  // The menu for `game`, whose table must outlive this one; null when it has no `modern`.
  const MenuTable* build(const MenuTable& game, const Known& known);
  const MenuTable* table() const { return built_ ? &table_ : nullptr; }
  // Whether the rows the console knows are others than when it was built.
  bool stale(const Known& known) const;
  void clear();

  // The search page's results for the words typed, when they have changed. `console`: whose
  // synonyms find a row too (the loaded game's own spellings); may be null.
  void refresh(ge::ui::Menu& menu, const ge::console::Console* console);
  // A press on a search's result (its row opened) or on the reset page (the page under it, or
  // every page, back to the defaults): true when it was one, and the menu wants a refresh.
  bool event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, Host& host);

 private:
  std::string_view keep(std::string text);
  std::span<const Choice> titled(std::span<const Choice> choices);
  Entry restyled(Entry e);
  // Each row's settings' synonyms in its words.
  void name_rows(ge::ui::Menu& menu, const ge::console::Cvars& cvars);

  bool built_ = false;
  MenuTable table_;
  std::vector<PageTitle> pages_;
  std::vector<Entry> entries_;
  std::vector<Control> keys_;
  std::deque<std::string> words_;
  std::deque<std::vector<Choice>> choices_;
  std::vector<std::pair<std::string_view, bool>>
      asked_;                    // each name asked of `Known`, and its answer
  std::string searched_ = "\n";  // the words the results stand for
  std::vector<std::pair<std::string, std::string>> hits_;
};

}  // namespace modern
}  // namespace shooters_edge::menu
