// THE PAGES RETURN TO CASTLE WOLFENSTEIN'S PACKS LAY OUT, run in the campaign: the briefing a
// level waits behind, the player's notebook, the books and papers found lying about, and the menu
// over the game. A list file names them (`ui/ingame.txt`; `ui/menus.txt` has the main menu's); the
// third generation's kit reads and runs the language (gen3/menu_stage.hpp), and what is here is
// what the game adds to it.
//
//   RtcwPages pages(host);
//   if (!pages.read(open, kRtcwIngamePages, &why)) ...
//   pages.told(event, parameter, text);              // each event of the player's: a paper opens
//   pages.advance(now_ms);  pages.draw(pieces);      // each frame, over the HUD
//   if (pages.up()) pages.key(...), pages.pointer(...);
//   if (pages.holds_the_world()) ...                 // the game stands still behind it
//
// THE NOTEBOOK has six pages, and the player reads those they were given (`held`, a bit each); it
// opens where it was last left. Next and previous go round the held ones. The reports on what was
// done are pages past 500 and need no giving: next from one is the first held page, previous the
// last. Nothing held: the cover.
//
// KEYS: Escape closes every page that does not fill the screen. A paper closes at any key, and
// the notebook at its own too. The briefing takes nothing but the first mouse button, so that no
// key held from the level before throws it away; its button lets the level begin
// (`RtcwPagesHost::begin`).
//
// ge:summary Return to Castle Wolfenstein's briefing, notebook, books, papers and game menu, run
// ge:keywords rtcw menu pages rtcw_pages notebook briefing clipboard book pregame showpage
// ge:keywords playerstart levelshot ingame-menu rtcw_turn_page popup give-page
// ge:skill ui gen3
// ge:test tests/rtcw_pages_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_file.hpp"
#include "gen3/menu_font.hpp"
#include "gen3/menu_stage.hpp"

namespace shooters_edge::menu {

inline constexpr const char* kRtcwIngamePages = "ui/ingame.txt";
inline constexpr const char* kRtcwMainPages = "ui/menus.txt";

struct RtcwNotebook {
  uint32_t held = 0;  // the pages the player was given, the first page the lowest bit
  int32_t at = 1;     // the page it lies open at, 0 the cover
  int32_t news = 0;   // what the HUD's note tells of: 0 nothing, 1 a page, 2 an objective
  std::string paper;  // the paper last found: the group of items that shows it
};

// A player who enters a level holds the first two pages.
void rtcw_notebook_begin(RtcwNotebook& book);

// The page `turn` leads to from `at`: 0 opens the book, 1 and -1 the next and the previous held
// page, 999 the last one, -999 the cover, over 500 that report.
int32_t rtcw_turn_page(uint32_t held, int32_t at, int32_t turn);

enum class RtcwPage : uint8_t { none, menu, briefing, notebook, book, paper };

struct RtcwPagesHost {
  ge::gen3::MenuHost menus;     // what the menus ask of the game; `word` is the pages' own
  ge::gen3::MenuFrame frame;    // what they show of it; the fonts and globals are the pages' own
  std::function<void()> begin;  // the briefing is read: the picture comes up and the level starts
  std::function<bool(const std::string& name)> has_picture;
  // A word of `uiScript` that is not the pages' own; false when the game has none such.
  std::function<bool(const std::string& word, ge::gen3::MenuArgs& args)> asked;
};

class RtcwPages {
 public:
  explicit RtcwPages(RtcwPagesHost host);
  RtcwPages(const RtcwPages&) = delete;
  RtcwPages& operator=(const RtcwPages&) = delete;

  // Every page of a list file. False with the reason in `why` when none could be read; a fault
  // that lost only a part is told too, and what was read stands.
  bool read(const ge::gen3::ScriptOpen& open, const std::string& list, std::string* why);

  // Each is false, and what was open stays, when the packs hold no such page.
  bool open_menu(std::string_view name);
  bool open_briefing();
  bool open_notebook();  // the news is read
  bool open_book(int32_t number);
  bool open_paper(std::string_view name);
  void close();

  // An event of the player's (server/rtcw_game_items.hpp): `text` is the paper's name the server
  // told for `parameter`. False: not one of the pages'.
  bool told(int32_t event, int32_t parameter, std::string_view text);

  RtcwPage showing() const { return stage_.showing() > 0 ? page_ : RtcwPage::none; }
  bool up() const { return stage_.showing() > 0; }
  // Books are read while the game goes on; every other page stops it.
  bool holds_the_world() const { return up() && page_ != RtcwPage::book; }

  void pointer(float x, float y);
  // `book_key`: the key the player has for the notebook. A typed letter: the kit's `kCharFlag`.
  void key(int32_t key, bool down, bool book_key = false);
  void advance(int32_t now_ms);
  void draw(std::vector<ge::gen3::MenuPiece>& out) const;
  // While the level the frame's `mapname` names loads: its briefing's picture and texts, whatever
  // is open. False: the packs have no such page.
  bool draw_loading(std::vector<ge::gen3::MenuPiece>& out) const;

  const ge::gen3::MenuFonts& fonts() const { return fonts_; }
  RtcwNotebook notebook;

 private:
  ge::gen3::MenuHost host_of(ge::gen3::MenuHost menus);
  bool open(std::string_view name, RtcwPage page);
  bool word(const std::string& word, ge::gen3::MenuArgs& args, ge::gen3::MenuSpot from);
  void turn(size_t menu, int32_t by);
  void picture_of_level(std::vector<ge::gen3::MenuPiece>& out, size_t first) const;

  std::function<void()> begin_;
  std::function<bool(const std::string&)> has_picture_;
  std::function<bool(const std::string&, ge::gen3::MenuArgs&)> asked_;
  ge::gen3::MenuSet set_;
  ge::gen3::MenuFonts fonts_;
  ge::gen3::MenuFrame frame_;
  ge::gen3::MenuStage stage_;
  RtcwPage page_ = RtcwPage::none;
};

}  // namespace shooters_edge::menu
