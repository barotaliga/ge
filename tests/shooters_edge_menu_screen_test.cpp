// The screen's rows on the modern menu's video page (menu/screen_page.hpp).
//
// ge:summary The video page's screen rows in every game: picked, applied, kept or let go, found
// ge:keywords test screen-page resolution aspect-ratio refresh-rate keep-settings video-page
// ge:skill ui platform
#include "shooters_edge/menu/screen_page.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge_screen_desk.hpp"

namespace {

namespace sm = shooters_edge::menu;

struct Window {
  ge::console::Console con;
  test_screen::FixedDesk desk;
  sm::GameMenu menu;
  sm::Host host;
  explicit Window(const sm::MenuTable& game) {
    menu.add_cvars(con);
    host.console = &con;
    menu.set_screen(&desk);
    host.table = &menu.set_table(game);
    menu.show(host, "main");
    menu.show(host, "video");
  }
  void frame(const ge::ui::MenuInput& in = {}) { menu.update(in, false, host, 0.02); }
  const ge::ui::Item* row(std::string_view id) { return menu.main().page("video")->find(id); }
  std::string shown(std::string_view id) {
    const ge::ui::Item* it = row(id);
    return it == nullptr || it->choices.empty() ? "" : it->choices[static_cast<size_t>(it->choice)];
  }
  void press(std::string_view id, const ge::ui::MenuInput& in) {
    CHECK(menu.main().focus(id));
    frame(in);
    frame();
  }
};

}  // namespace

TEST(every_games_video_page_has_the_screens_lists_and_asks_before_it_keeps) {
  for (const sm::MenuTable* game : {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()}) {
    Window w(*game);
    w.frame();
    CHECK(w.shown("screen_mode") == "Window" && w.shown("screen_size") == "960 x 600");
    CHECK(w.row("screen_display") != nullptr && !w.row("screen_mode")->hint.empty());
    CHECK(w.row("vid_fullscreen") == nullptr);
    w.press("screen_mode", {.right = true});
    w.press("screen_mode", {.right = true});
    CHECK(w.shown("screen_mode") == "Fullscreen" && w.shown("screen_size") == "2880 x 1800");
    w.press("screen_size", {.right = true});
    CHECK(w.shown("screen_size") == "1920 x 1200");
    CHECK(w.desk.left == 0);  // stepping through the lists changes nothing on the screen

    w.press("screen_apply", {.accept = true});
    CHECK(w.menu.main().top().id == "screen_keep" && w.desk.tried.mode.width == 1920);
    w.desk.left = 0;  // nobody answered
    w.frame();
    CHECK(w.menu.main().top().id == "video" && w.shown("screen_mode") == "Window");

    w.press("screen_mode", {.left = true});  // round to the last: Fullscreen
    w.press("screen_apply", {.accept = true});
    CHECK(w.menu.main().top().id == "screen_keep");
    w.frame({.back = true});
    w.frame();
    CHECK(w.desk.left == 0 && w.menu.main().top().id == "video");
    CHECK(w.menu.open());

    w.press("screen_mode", {.left = true});
    w.press("screen_apply", {.accept = true});
    w.press("screen_keep_it", {.accept = true});
    CHECK(w.desk.kept.cover == ge::ui::ScreenCover::full);
    CHECK(w.menu.main().top().id == "video" && w.shown("screen_mode") == "Fullscreen");
  }
}

TEST(the_rows_stand_when_the_pages_are_built_again_and_not_on_a_games_own_page) {
  Window w(sm::q2_menu());
  w.con.cvars().add({.name = "vid_hdr", .fallback = "0"});  // a row the page gains
  w.frame();
  CHECK(w.row("vid_hdr") != nullptr && w.row("screen_size") != nullptr);
  w.con.execute("menu_modern 0");
  w.frame();
  CHECK(w.row("screen_size") == nullptr);
  w.con.execute("menu_modern 1");
  w.frame();
  CHECK(w.row("screen_size") != nullptr);
}
