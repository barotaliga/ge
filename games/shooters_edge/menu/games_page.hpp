// SHOOTER'S EDGE'S SELECT GAME PAGE (the main menu's first row, `menu_games`): two lists of plain
// rows in the menu's own small letters. The first names the games added on this computer
// (client/content/installs.hpp: each `fs_basedir_<id>` set by ADD GAME, any folder loaded, or the
// console), each with its edition after it ("Quake (full game)"), then ADD GAME. A game never
// added is not listed. The second, one game's own, is what that install can play: the original
// game, its mission packs (a mod is played by the console's `gamedir`).
//
// - ENTER on a game opens its list; ENTER there opens the install with that row's folder
//   (`GamesAction::open`, `chosen()`), or goes back to the main menu when it is playing already.
// - ADD GAME asks the window for the desktop's folder chooser (`GamesAction::browse`): a folder
//   holding a game the shell plays is added and loaded, whichever it turns out to be.
// - A folder that held no game the shell knows comes back as a note (`set_note`) in the footer.
// - UP and DOWN choose, ENTER (or a click) picks, ESCAPE goes back one list, then to the main menu.
// - The rows keep a fixed step and stop above the foot (whose the games are, the note); a list
//   longer than that scrolls with the focus (`first_line`) and says which rows are up
//   (`range_words`), so no list ever reaches the foot.
//
// Drawn in the modern menu's look, in a loaded classic game's (classic_pages.hpp), or by a game's
// own look (own_look.hpp `games`), each from the same `lines()`.
//
// ge:summary The SELECT GAME page: the games as rows, each opening its original and packs
// ge:keywords menu select-game games-page submenu game-names mission-pack add-game browse
// ge:keywords menu_games original-game scroll game-line
// ge:skill ui
// ge:test tests/shooters_edge_menu_games_page_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/menu/classic_art.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"
#include "ui/menu_view.hpp"

namespace shooters_edge::menu {

// One game the page offers.
struct GameRow {
  std::string id = {};       // its content profile's id (shooters_edge/classic/content/profile.hpp)
  std::string install = {};  // its install, as its fs_basedir_<id> names it
  std::string edition = {};  // that install's edition in the game's words ("Shareware"), "" unknown
  bool playing = false;      // the game loaded now: its row lit
  bool remixed = false;      // classic remix plays the loaded game with it: its row half lit
  // A mission pack's row, after its game's: its folder (played over the game's install)
  // and its title; both "" for the game's own row.
  std::string pack = {};
  std::string pack_name = {};
};

// `into` and `out`: another list came up (the menu's sounds); the page goes on.
enum class GamesAction : uint8_t { none, into, out, leave, open, browse };

// One row of the list up, as every look writes it.
struct GameLine {
  std::string text = {};   // "Quake (full game)", "Original Quake", "Scourge of Armagon"
  std::string brief = {};  // what to write where `text` is too wide ("" none shorter)
  bool playing = false;    // this is what plays now
  bool remixed = false;    // classic remix plays the loaded game with it
  int row = -1;            // its index in `games()`; -1 ADD GAME
};

class GamesPage {
 public:
  // What the window knows of the games, asked each time the page opens.
  using Lister = std::function<std::vector<GameRow>()>;
  void set_lister(Lister lister) { lister_ = std::move(lister); }
  // The rows in place of the lister's (a lab's, a test's).
  void set_games(std::vector<GameRow> rows) {
    rows_ = std::move(rows);
    show_list({}, 0);
  }
  const std::vector<GameRow>& games() const { return rows_; }
  // The rows as the lister gives them now (the rows set when there is none), the page untouched.
  std::vector<GameRow> list() const { return lister_ ? lister_() : rows_; }

  // The page opened on the games: the rows asked for, the focus on the one playing (else the
  // first).
  void open();
  // The same, on the playing game's own list when there is one (a game menu's MODS row).
  void open_playing();
  // The rows of the list up, and the game whose list it is ("" the games).
  std::vector<GameLine> lines() const;
  const std::string& game() const { return game_; }
  // The first row to draw where `fits` do, the focus kept in view.
  int first_line(int fits);
  // "3-12 of 20" where `fits` of the rows are drawn from `first`; "" when all are.
  std::string range_words(int first, int fits) const;
  GamesAction input(const ge::ui::MenuInput& in);
  // The game picked (after open or browse; browse from the last row: an empty id).
  const GameRow& chosen() const { return chosen_; }
  // Why the last folder picked did not load ("" clears it).
  void set_note(std::string note) { note_ = std::move(note); }
  const std::string& note() const { return note_; }
  int selected() const { return selected_; }

  void draw(ge::ui::DrawList& list, int width, int height, const ge::ui::MenuStyle& style);
  void draw_classic(ge::ui::DrawList& list, const ClassicArt& art, int width, int height, double t);
  const std::vector<std::string>& problems() const { return problems_; }
  // A look that draws the page itself (own_look.hpp `games`) hands back the rows' boxes, index
  // for index with `lines()` (an empty box: scrolled away), and what it found wrong.
  void set_cells(std::vector<ge::ui::Rect> cells, std::vector<std::string> problems) {
    cells_ = std::move(cells);
    problems_ = std::move(problems);
  }

 private:
  int hit(float x, float y) const;
  void show_list(std::string game, int focus);  // `game`'s own list, or the games ("")
  int line_playing() const;                     // the row playing in the list up, else the first

  Lister lister_;
  std::vector<GameRow> rows_;
  GameRow chosen_;
  std::string note_;
  std::string game_;  // the game whose own list is up, "" the games
  int selected_ = 0, first_ = 0;
  std::vector<ge::ui::Rect> cells_;
  std::vector<std::string> problems_;
};

}  // namespace shooters_edge::menu
