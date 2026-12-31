// The crosshair row of every game's menu (games/shooters_edge/menu/crosshair_preview.hpp): eleven
// values onto `r_crosshair`, and the style shown drawn beside the page while the row has the focus.
//
// ge:summary Tests the crosshair row in each game's menu and its live preview
// ge:keywords test menu r_crosshair crosshair-style preview crosshair_plate
// ge:skill ui testing
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace sm = shooters_edge::menu;

TEST(the_crosshair_row_in_each_games_menu_sets_the_style_and_shows_it) {
  const struct {
    const sm::MenuTable* table;
    const char* page;
  } games[] = {
      {&sm::classic_menu(), "video"}, {&sm::q2_menu(), "crosshair"}, {&sm::q3_menu(), "prefs"}};
  for (const auto& game : games) {
    ge::console::Console con;
    ge::hud::CrosshairSettings s;
    ge::hud::add_crosshair_cvars(con.cvars(), s);
    sm::GameMenu g;
    g.add_cvars(con);
    con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
    g.set_table(*game.table);
    sm::Host host{.console = &con, .table = game.table, .crosshair = &s};
    g.show(host, game.page);
    ge::ui::Page* page = g.main().page(game.page);
    ge::ui::Item* row = page != nullptr ? page->find(sm::kCrosshairStyleRow) : nullptr;
    CHECK_MSG(row != nullptr && !row->disabled && row->choices.size() == 11, game.page);
    if (row == nullptr) continue;
    CHECK(row->choice == 0 && s.style == 0);
    row->choice = 10;
    sm::apply_event({.kind = ge::ui::EventKind::changed,
                     .page = game.page,
                     .item = std::string(sm::kCrosshairStyleRow)},
                    g.main(), host);
    CHECK_MSG(s.style == 10, game.page);

    // The preview: on its row alone, and only for one of the ten.
    const auto drawn = [&] {
      ge::ui::DrawList list;
      sm::draw_crosshair_preview(list, g.main(),
                                 std::vector<ge::ui::Rect>(page->items.size(), {100, 100, 200, 16}),
                                 &s, 1280, 720);
      return list.size();
    };
    page->focus = static_cast<int>(row - page->items.data());
    CHECK_MSG(drawn() > 1, game.page);  // the plate and the style
    s.style = 0;
    CHECK(drawn() == 0);
    s.style = 3;
    page->focus = page->focus == 0 ? 1 : 0;
    CHECK(drawn() == 0);
  }
}

TEST(the_preview_stands_beside_the_rows_and_inside_the_window) {
  const auto inside = [](const ge::ui::Rect& r) {
    return r.w > 0 && r.x >= 0 && r.y >= 0 && r.right() <= 640 && r.bottom() <= 480;
  };
  const ge::ui::Rect right =
      sm::crosshair_plate({{100, 0, 200, 16}, {100, 200, 250, 16}}, 1, 640, 480);
  CHECK(inside(right) && right.x > 350 && right.y < 208 && right.bottom() > 208);
  const ge::ui::Rect left = sm::crosshair_plate({{300, 200, 330, 16}}, 0, 640, 480);
  CHECK(inside(left) && left.right() < 300);
  const ge::ui::Rect corner = sm::crosshair_plate({{0, 200, 640, 16}}, 0, 640, 480);
  CHECK(inside(corner) && corner.y > 216);
  CHECK(inside(sm::crosshair_plate({{100, 0, 200, 16}}, 0, 640, 480)));  // the top row
}
