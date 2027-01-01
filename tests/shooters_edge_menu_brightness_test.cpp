// The Brightness row's test picture (games/shooters_edge/menu/brightness_row.hpp): each game's row
// shows it in the tone the game hands in, brighter to the right, and it stands clear of the rows.
//
// ge:summary Tests the brightness test picture beside each game's row, and where it stands
// ge:keywords test menu brightness gamma test-picture brightness_place tone modern-menu
// ge:skill ui testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/brightness_row.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "ui/brightness.hpp"

namespace sm = shooters_edge::menu;

TEST(each_games_brightness_row_brightens_to_the_right_and_shows_the_picture) {
  for (const sm::MenuTable* game : {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()}) {
    ge::console::Console con;
    con.cvars().add({.name = "gamma", .fallback = "1"});
    con.cvars().add({.name = "vid_classic", .fallback = "0"});
    sm::GameMenu g;
    g.add_cvars(con);
    sm::Host host{.console = &con, .table = &g.set_table(*game)};
    int asked = 0;
    host.tone = [&asked](float[3]) { ++asked; };
    g.show(host, "video");
    ge::ui::Page* page = g.main().page("video");
    ge::ui::Item* row = page != nullptr ? page->find("gamma") : nullptr;
    CHECK(row != nullptr);
    if (row == nullptr) continue;
    CHECK(row->value == 50);
    row->value = 100;
    sm::apply_event({.kind = ge::ui::EventKind::changed, .page = "video", .item = "gamma"},
                    g.main(), host);
    CHECK(con.cvars().find("gamma")->value == "0.5");  // the brightest

    page->focus = static_cast<int>(row - page->items.data());
    const std::vector<ge::ui::Rect> rows(page->items.size(), {100, 100, 400, 16});
    const auto drawn = [&] {
      ge::ui::DrawList list;
      sm::dress_brightness(g.main(), host);
      sm::draw_brightness_picture(list, g.main(), rows, 1280, 720);
      return list.size();
    };
    CHECK(drawn() > 8 && asked > 8);
    CHECK(row->hint == ge::ui::kBrightnessLine);
    page->focus = page->focus == 0 ? 1 : 0;
    CHECK(drawn() == 0);
    page->focus = static_cast<int>(row - page->items.data());
    con.cvars().set("vid_classic", "1", ge::console::Source::local);
    CHECK(drawn() > 8);  // the modern menu's page is ours in every look
  }
}

TEST(the_picture_stands_clear_of_the_rows) {
  const std::vector<std::vector<ge::ui::Rect>> pages = {
      {{100, 100, 400, 16}, {100, 400, 420, 16}},  // room at the right
      {{800, 100, 400, 16}, {800, 690, 460, 16}},  // at the left
  };
  for (const auto& rows : pages) {
    const ge::ui::Rect p = sm::brightness_place(rows, 1, 1280, 720);
    CHECK(p.h >= 80 && p.x >= 0 && p.y >= 0 && p.right() <= 1280 && p.bottom() <= 720);
    CHECK(std::fabs(p.w / p.h - 16.0f / 9) < 0.05f);
    for (const ge::ui::Rect& r : rows)
      CHECK(p.x >= r.right() || p.right() <= r.x || p.y >= r.bottom() || p.bottom() <= r.y);
  }
  // A page as wide as the window: under the slider and the row after it, at the right edge.
  const std::vector<ge::ui::Rect> wide = {{60, 300, 1160, 16}, {60, 320, 1160, 16}};
  const ge::ui::Rect p = sm::brightness_place(wide, 0, 1280, 720);
  CHECK(p.h >= 80 && p.x > 960 && p.right() <= 1280 && p.y > 336 && p.bottom() < 720);
  CHECK(sm::brightness_place({{0, 0, 1280, 720}}, 0, 1280, 720).w == 0);
}
