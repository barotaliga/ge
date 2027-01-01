// The crosshair row of every game's menu (games/shooters_edge/menu/crosshair_preview.hpp): eleven
// values onto `r_crosshair`, and the style shown drawn beside the page while the row has the focus;
// and the modern Crosshair page (crosshair_page.hpp): its shape rows, the preview that follows
// them, and a code copied in one game and pasted in the next.
//
// ge:summary Tests the crosshair row in each game's menu, its live preview, and its code shared
// ge:keywords test menu r_crosshair crosshair-style preview crosshair_plate copy-code paste-code
// ge:skill ui testing
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "hud/crosshair.hpp"
#include "hud/crosshair_code.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/crosshair_page.hpp"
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
                                 &s, {}, 1280, 720);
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

namespace {

// A game's window on the modern menu's Crosshair page, its clipboard `clip`.
struct Window {
  ge::hud::CrosshairSettings s;
  ge::console::Console con;
  sm::GameMenu menu;
  sm::Host host;
  Window(const sm::MenuTable& game, std::string& clip, std::vector<uint8_t> palette = {}) {
    ge::hud::add_crosshair_cvars(con.cvars(), s);
    con.cvars().add({.name = "cg_drawcrosshair", .fallback = "4"});  // one game's own `crosshair`
    ge::hud::add_crosshair_code_command(con, s, {}, {});
    menu.add_cvars(con);
    con.cvars().set("menu_advanced", "1", ge::console::Source::local);
    host = {.console = &con, .table = &menu.set_table(game), .crosshair = &s};
    host.colours = [colours = std::move(palette)] { return colours; };
    host.copy = [&clip](std::string_view text) {
      clip = text;
      return true;
    };
    host.paste = [&clip] { return clip; };
    menu.show(host, sm::kCrosshairPage);
    frame({});
  }
  void frame(const ge::ui::MenuInput& in) { menu.update(in, false, host, 0.02); }
  const ge::ui::Item& row(std::string_view id) {
    static const ge::ui::Item none;
    const ge::ui::Item* it = menu.main().page(sm::kCrosshairPage)->find(id);
    CHECK_MSG(it != nullptr, std::string(id));
    return it != nullptr ? *it : none;
  }
  void press(std::string_view id) {
    menu.main().focus(id);
    frame({.accept = true});
  }
  size_t drawn() {
    ge::ui::DrawList list;
    const size_t rows = menu.main().top().items.size();
    sm::draw_crosshair_preview(
        list, menu.main(), std::vector<ge::ui::Rect>(rows, {100, 100, 200, 16}), &s, {}, 1280, 720);
    return list.size();
  }
};

}  // namespace

TEST(a_crosshairs_code_copied_in_one_game_is_the_same_crosshair_in_the_next) {
  const sm::MenuTable* const games[] = {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()};
  std::string clip;
  std::vector<uint8_t> palette(768, 0);
  palette[5 * 3] = 255, palette[5 * 3 + 1] = 128;  // colour 5 is orange in the first game alone
  auto from = std::make_unique<Window>(*games[0], clip, palette);
  ge::console::Cvars& cv = from->con.cvars();
  for (const auto& [name, value] : {std::pair{"r_crosshair", "2"},
                                    {"crosshair_color", "5"},
                                    {"crosshair_gap", "6"},
                                    {"crosshair_thickness", "1.5"},
                                    {"crosshair_outline", "0"},
                                    {"crosshair_size", "1.2"}})
    cv.set(name, value, ge::console::Source::local);
  from->frame({});
  from->press(sm::kCopyCode);
  CHECK_MSG(from->row(sm::kCopyCode).text == "Copied", from->row(sm::kCopyCode).text);
  CHECK(from->row(sm::kCopyCode).hint.starts_with(clip) && clip.starts_with("CH-"));
  from->frame({.up = true});  // the focus moved on: the row's own words again
  CHECK(from->row(sm::kCopyCode).text == "Copy Code");

  for (const sm::MenuTable* game : games) {
    Window to(*game, clip);
    const std::string who(game->game);
    CHECK_MSG(to.row("crosshair_gap").disabled && to.row(sm::kCopyCode).disabled, who);
    CHECK_MSG(!to.row(sm::kPasteCode).disabled && to.drawn() == 0, who);
    to.press(sm::kPasteCode);
    CHECK_MSG(to.row(sm::kPasteCode).text == "Pasted", who + ": " + to.row(sm::kPasteCode).hint);
    CHECK_MSG(to.s.style == 2 && to.s.colour == "255 128 0" && to.s.gap == 6 &&
                  to.s.thickness == 1.5 && to.s.outline == 0 && to.s.size == 1.2,
              who);
    CHECK_MSG(!to.row("crosshair_gap").disabled && !to.row(sm::kCopyCode).disabled, who);
    // The sliders write the settings the preview draws from, whatever row has the focus.
    to.menu.main().focus("crosshair_gap");
    to.frame({.right = true});
    CHECK_MSG(to.s.gap == 7 && to.row("crosshair_gap").value == 7, who);
    CHECK_MSG(to.drawn() > 1, who);
  }
}

TEST(a_wrong_code_says_so_and_changes_nothing) {
  std::string clip;
  Window w(sm::q1_menu(), clip);
  w.press(sm::kPasteCode);
  CHECK(w.row(sm::kPasteCode).hint == "Nothing is copied. Copy a crosshair code first.");
  clip = "good game all";
  w.press(sm::kPasteCode);
  CHECK(w.row(sm::kPasteCode).text == "Paste Code" && w.s.style == 0);
  CHECK_MSG(w.row(sm::kPasteCode).hint.starts_with("That is not a crosshair code"),
            w.row(sm::kPasteCode).hint);
}
