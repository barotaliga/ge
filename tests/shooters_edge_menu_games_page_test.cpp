// SELECT GAME (games/shooters_edge/menu/games_page.hpp): the games' list and one game's own, the
// words of their rows, and that no row of either ever reaches the foot, however many games and
// packs there are: a long list scrolls, in the classic look and the modern one.
//
// ge:summary Tests SELECT GAME's two lists: their words, the keys between them, the foot kept clear
// ge:keywords test select-game games-page submenu classic modern foot mission-packs scroll
// ge:skill ui testing
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/games_page.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/paint.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

// Every game with an install, Quake with both its packs and `more` more, its second pack playing.
std::vector<sm::GameRow> rows_with(int more) {
  std::vector<sm::GameRow> rows = {
      {.id = "q1", .install = "/a", .edition = "Full game"},
      {.id = "q1", .install = "/a", .pack = "hipnotic", .pack_name = "Scourge of Armagon"},
      {.id = "q1",
       .install = "/a",
       .playing = true,
       .pack = "rogue",
       .pack_name = "Dissolution of Eternity"}};
  for (int i = 0; i < more; i++) {
    const std::string name = "pack" + std::to_string(i);
    rows.push_back({.id = "q1", .install = "/a", .pack = name, .pack_name = name});
  }
  rows.push_back({.id = "q2", .install = "/b", .edition = "Demo", .remixed = true});
  rows.push_back({.id = "q3", .install = "/c"});
  rows.push_back({.id = "rtcw", .install = "/d", .edition = "Full game"});
  return rows;
}

MenuInput key(bool MenuInput::*which) {
  MenuInput in;
  in.*which = true;
  return in;
}

}  // namespace

TEST(select_game_lists_the_games_then_each_games_own) {
  sm::GamesPage page;
  page.set_games(rows_with(1));
  page.open();
  const auto words = [&] {
    std::string all;
    for (const sm::GameLine& l : page.lines()) all += l.text + (l.playing ? "*|" : "|");
    return all;
  };
  CHECK_MSG(words() ==
                "Quake (full game)*|Quake II (demo)|Quake III Arena|"
                "Return to Castle Wolfenstein (full game)|Add game|",
            words());
  CHECK(page.lines()[1].remixed);
  // ENTER: the game's own list, on what plays; its own row picked opens it with no folder over it.
  CHECK(page.input(key(&MenuInput::accept)) == sm::GamesAction::into && page.game() == "q1");
  CHECK_MSG(words() == "Original Quake|Scourge of Armagon|Dissolution of Eternity*|pack0|",
            words());
  CHECK(page.selected() == 2);
  CHECK(page.input(key(&MenuInput::accept)) == sm::GamesAction::leave);  // playing already
  page.input(key(&MenuInput::down));
  CHECK(page.input(key(&MenuInput::accept)) == sm::GamesAction::open);
  CHECK(page.chosen().pack == "pack0" && page.chosen().install == "/a");
  page.input(key(&MenuInput::down));  // round to the first
  CHECK(page.input(key(&MenuInput::accept)) == sm::GamesAction::open && page.chosen().pack.empty());
  // ESCAPE: the games again, on the game left, then the main menu.
  CHECK(page.input(key(&MenuInput::back)) == sm::GamesAction::out && page.game().empty());
  CHECK(page.selected() == 0);
  CHECK(page.input(key(&MenuInput::back)) == sm::GamesAction::leave);
  // A game menu's MODS row opens the playing game's own list at once.
  page.open_playing();
  CHECK(page.game() == "q1" && page.selected() == 2);
}

TEST(no_row_of_select_game_reaches_the_foot_in_the_classic_look) {
  for (const float screen : {200.0f, 240.0f}) {
    sm::ClassicArt art;
    art.glyphs = make_image(128, 128, hex(0xffffff));
    art.game = screen == 200 ? "q1" : "q2";
    art.screen = screen;
    for (const int more : {0, 1, 40}) {
      sm::GamesPage page;
      page.set_games(rows_with(more));
      for (const bool own_list : {false, true}) {
        own_list ? page.open_playing() : page.open();
        for (size_t step = 0; step < page.lines().size(); step++) {
          DrawList dl;
          dl.begin(1280, 720);
          page.draw_classic(dl, art, 1280, 720, 0);
          CHECK(page.problems().empty());
          std::vector<float> ys;  // the glyphs' rows, the foot's the lowest
          for (const auto& c : dl.cmds())
            if (c.box.image == &art.glyphs && c.box.rect.h < 40) ys.push_back(c.box.rect.y);
          const float foot = *std::max_element(ys.begin(), ys.end());
          const float glyph = 8 * 3;
          for (const float y : ys) CHECK_MSG(y == foot || y + glyph <= foot, std::to_string(y));
          page.input(key(&MenuInput::down));
        }
      }
    }
  }
}

TEST(no_row_of_select_game_reaches_the_foot_in_the_modern_look) {
  const MenuStyle style;
  for (const auto& [w, h] : {std::pair{1280, 720}, {1920, 1080}, {960, 540}, {390, 844}})
    for (const int more : {0, 1, 40}) {
      sm::GamesPage page;
      page.set_games(rows_with(more));
      for (const bool own_list : {false, true}) {
        own_list ? page.open_playing() : page.open();
        page.input(key(&MenuInput::up));
        DrawList dl;
        dl.begin(w, h);
        page.draw(dl, w, h, style);
        CHECK(page.problems().empty());
        float foot = 1e9f, lowest = 0;
        for (const auto& c : dl.cmds()) {
          if (c.kind == CmdKind::text && c.text.text.starts_with("Shooter's Edge is"))
            foot = c.text.baseline - c.text.size;
          else if (c.kind == CmdKind::text)
            lowest = std::max(lowest, c.text.baseline);
          else if (c.kind == CmdKind::box && c.box.rect.w < static_cast<float>(w))
            lowest = std::max(lowest, c.box.rect.y + c.box.rect.h);
        }
        CHECK_MSG(lowest < foot, std::to_string(w) + "x" + std::to_string(h) + ": " +
                                     std::to_string(lowest) + " vs " + std::to_string(foot));
      }
    }
}
