// SELECT GAME (games/shooters_edge/menu/games_page.hpp) in the classic look: both games and all
// their mission packs on Quake II's 240-line screen close up to end above the foot's line, and a
// list no spacing can fit is a problem the page says.
//
// ge:summary Tests SELECT GAME's classic list: every row above the foot, an overlong list said
// ge:keywords test select-game games-page classic foot mission-packs layout problems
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

// Quake II's SELECT GAME with both games and all their packs: the rows close up to end above
// the foot's line, and a list no spacing can fit is said.
TEST(classic_games_page_ends_above_its_foot) {
  sm::ClassicArt art;
  art.glyphs = make_image(128, 128, hex(0xffffff));
  art.pictures.emplace("m_main_game", make_image(99, 32, hex(0x2c2c2c)));
  art.game = "q2";  // what Quake II's adapter says of its plates
  art.screen = 240;
  art.game_rows = {.name = 32, .ease = 12, .edition = 2};
  CHECK(art.of("q2"));
  std::vector<sm::GameRow> rows = {{.id = "q1", .install = "/a", .edition = "Registered"},
                                   {.id = "q1", .pack = "hipnotic", .pack_name = "Scourge"},
                                   {.id = "q1", .pack = "rogue", .pack_name = "Dissolution"},
                                   {.id = "q2", .install = "/b", .edition = "Full game"},
                                   {.id = "q2", .pack = "xatrix", .pack_name = "The Reckoning"},
                                   {.id = "q2", .pack = "rogue", .pack_name = "Ground Zero"}};
  const auto draw = [&](sm::GamesPage& page) {
    DrawList dl;
    dl.begin(1280, 720);
    page.draw_classic(dl, art, 1280, 720, 0);
    std::vector<float> ys;  // the glyphs' rows, the foot's the lowest
    for (const auto& c : dl.cmds())
      if (c.box.image == &art.glyphs) ys.push_back(c.box.rect.y);
    return ys;
  };
  sm::GamesPage page;
  page.set_games(rows);
  const std::vector<float> ys = draw(page);
  CHECK(page.problems().empty());
  const float foot = *std::max_element(ys.begin(), ys.end());
  for (const float y : ys) CHECK_MSG(y == foot || y + 8 * 3 <= foot, std::to_string(y));
  for (int i = 0; i < 12; i++) rows.push_back(rows[1]);
  page.set_games(rows);
  draw(page);
  CHECK(!page.problems().empty());
}

// The modern SELECT GAME with both games and all their packs on a 720-line screen: every card,
// the ADD GAME row and every word in them end above the foot's line ("not made or endorsed"),
// and a list no spacing can fit is said.
TEST(modern_games_page_ends_above_its_foot) {
  std::vector<sm::GameRow> rows = {
      {.id = "q1", .install = "/a", .edition = "Registered", .playing = true},
      {.id = "q1", .pack = "hipnotic", .pack_name = "Scourge of Armagon"},
      {.id = "q1", .pack = "rogue", .pack_name = "Dissolution of Eternity"},
      {.id = "q2", .install = "/b", .edition = "Full game"},
      {.id = "q2", .pack = "xatrix", .pack_name = "The Reckoning"},
      {.id = "q2", .pack = "rogue", .pack_name = "Ground Zero"}};
  const MenuStyle style;
  for (const auto& [w, h] : {std::pair{1280, 720}, {1920, 1080}, {960, 540}}) {
    sm::GamesPage page;
    page.set_games(rows);
    DrawList dl;
    dl.begin(w, h);
    page.draw(dl, w, h, style);
    CHECK_MSG(page.problems().empty(), page.problems().empty() ? "" : page.problems().front());
    float foot_top = 1e9f, lowest = 0;
    std::vector<Rect> cards;
    for (const auto& c : dl.cmds()) {
      if (c.kind == CmdKind::text && c.text.text.find("endorsed") != std::string::npos)
        foot_top = c.text.baseline - c.text.size;
      if (c.kind == CmdKind::box && c.box.image == nullptr && c.box.rect.w < static_cast<float>(w))
        cards.push_back(c.box.rect);
    }
    for (const auto& c : dl.cmds()) {
      if (c.kind == CmdKind::text && c.text.text.find("endorsed") == std::string::npos)
        lowest = std::max(lowest, c.text.baseline);
      if (c.kind == CmdKind::box && c.box.rect.w < static_cast<float>(w))
        lowest = std::max(lowest, c.box.rect.y + c.box.rect.h);
    }
    CHECK(cards.size() == rows.size() + 1);
    CHECK_MSG(lowest < foot_top, std::to_string(w) + "x" + std::to_string(h) + ": " +
                                     std::to_string(lowest) + " vs " + std::to_string(foot_top));
    // Each game's edition inside its card.
    for (const auto& c : dl.cmds())
      if (c.kind == CmdKind::text && (c.text.text == "Registered" || c.text.text == "Full game")) {
        bool inside = false;
        for (const Rect& r : cards)
          inside = inside || (c.text.baseline - c.text.size >= r.y && c.text.baseline <= r.y + r.h);
        CHECK_MSG(inside, c.text.text);
      }
  }
  for (int i = 0; i < 12; i++) rows.push_back(rows[1]);
  sm::GamesPage page;
  page.set_games(rows);
  DrawList dl;
  dl.begin(1280, 720);
  page.draw(dl, 1280, 720, style);
  CHECK(!page.problems().empty());
}
