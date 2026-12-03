// Quake III Arena's main menu (games/shooters_edge/q3/menu/q3_pages.hpp): the root in the game's
// words, SETUP and its pages, a game option read from its setting and written back (one of them
// inverted), rows dimmed until the console knows their name, the in-game page ESCAPE opens in an
// arena and what its rows run, and Quake's campaign pages left out.
//
// ge:summary Tests Quake III Arena's menu table: its pages, game options, dimming, in-game page
// ge:keywords test q3-menu menu setup game-options in-game-page team-page dimmed
// ge:skill ui testing
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/q3/client/q3_adapter.hpp"
#include "shooters_edge/q3/menu/q3_pages.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  void command(const char* name) {
    con.add_command(name, "", [this, name](ge::console::Console&, const ge::console::Args& a) {
      ran.push_back(std::string(name) + (a.size() > 1 ? " " + a.rest(0) : ""));
    });
  }
};

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p != nullptr ? p->find(id) : nullptr;
}

std::vector<std::string_view> words(const sm::MenuTable& t, std::string_view page) {
  std::vector<std::string_view> out;
  for (const sm::Entry& e : t.entries)
    if (e.page == page && e.kind != ItemKind::label) out.push_back(e.text);
  return out;
}

}  // namespace

TEST(the_adapter_hands_out_the_games_own_table) {
  const auto& a = shooters_edge::client::q3_adapter();
  CHECK(&a.menu(a) == &sm::q3_menu());
  CHECK(sm::q3_menu().game == "q3" && sm::q3_menu().in_level == "game");
}

TEST(the_root_and_the_in_game_page_read_in_the_games_words) {
  const sm::MenuTable& t = sm::q3_menu();
  const std::vector<std::string_view> root = {"SELECT GAME", "SINGLE PLAYER", "MULTIPLAYER",
                                              "SETUP",       "DEMOS",         "CINEMATICS",
                                              "MODS",        "EXIT"};
  const std::vector<std::string_view> arena = {
      "START",       "ADD BOTS",      "REMOVE BOTS", "TEAM ORDERS", "SETUP",
      "SERVER INFO", "RESTART ARENA", "RESUME GAME", "LEAVE ARENA", "EXIT GAME"};
  CHECK(words(t, "main") == root);
  CHECK(words(t, "game") == arena);
  CHECK(words(t, "prefs").size() == 13);  // the game's eleven, the lagometer, back
}

TEST(every_row_s_page_and_door_exist_and_the_campaign_s_do_not) {
  const sm::MenuTable& t = sm::q3_menu();
  const Menu m = sm::build_menu(t);
  for (const sm::Entry& e : t.entries) {
    CHECK_MSG(m.page(e.page) != nullptr, std::string(e.page));
    if (!e.opens.empty()) CHECK_MSG(m.page(e.opens) != nullptr, std::string(e.opens));
    CHECK_MSG(e.page != "single" && e.page != "newgame" && e.page != "help", std::string(e.id));
  }
  // The pages shared with Quake keep its rows: the match hosted, the picture.
  CHECK(item(m, "host", "start") != nullptr && item(m, "video", "vid_fullscreen") != nullptr);
  CHECK(item(m, "multi", "join") != nullptr);
  CHECK(item(m, "main", "single")->opens == "host");
}

TEST(a_game_option_is_its_setting_and_dims_until_it_is_known) {
  World w;
  w.con.cvars().add({.name = "cg_marks", .fallback = "1"});
  w.con.cvars().add({.name = "r_fastsky", .fallback = "0"});
  w.con.cvars().add({.name = "cg_drawcrosshair", .fallback = "4"});
  w.con.cvars().add({.name = "cg_brasstime", .fallback = "2500"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "prefs");
  const Menu& m = g.main();
  CHECK(item(m, "prefs", "cg_marks")->on && !item(m, "prefs", "cg_marks")->disabled);
  CHECK(item(m, "prefs", "r_fastsky")->on);  // the high quality sky: on while fast sky is off
  CHECK(item(m, "prefs", "cg_drawcrosshair")->choice == 4);
  CHECK(item(m, "prefs", "cg_brasstime")->choice == 1);
  CHECK(item(m, "prefs", "cg_simpleitems")->disabled);  // no such setting in this console
  g.main().page("prefs")->find("r_fastsky")->on = false;
  sm::apply_event({.kind = EventKind::changed, .page = "prefs", .item = "r_fastsky"}, g.main(),
                  host);
  CHECK(w.con.cvars().find("r_fastsky")->value == "1");
  g.main().page("prefs")->find("cg_brasstime")->choice = 0;
  sm::apply_event({.kind = EventKind::changed, .page = "prefs", .item = "cg_brasstime"}, g.main(),
                  host);
  CHECK(w.con.cvars().find("cg_brasstime")->value == "0");
}

TEST(escape_in_an_arena_opens_the_in_game_page_and_its_rows_run) {
  World w;
  for (const char* c : {"team", "map_restart", "disconnect", "kick", "quit"}) w.command(c);
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(g.open() && g.main().top().id == "game");
  const Menu& m = g.main();
  CHECK(!item(m, "game", "start")->disabled && !item(m, "game", "restart")->disabled);
  CHECK(item(m, "game", "addbot")->disabled);  // no bots to add in this console
  CHECK(item(m, "game", "orders")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "game", .item = "restart"}, g.main(),
                        host) == sm::Outcome::close);
  CHECK(w.ran.back() == "map_restart");
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "game", .item = "kickbots"},
                        g.main(), host) == sm::Outcome::close);
  CHECK(w.ran.back() == "kick allbots");
  g.show(host, "team");
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "team", .item = "blue"}, g.main(),
                        host) == sm::Outcome::close);
  CHECK(w.ran.back() == "team blue");
  // Out of an arena ESCAPE opens the root.
  g.hide();
  host.in_level = false;
  g.update({}, true, host, 0.016);
  CHECK(g.open() && g.main().top().id == "main");
}
