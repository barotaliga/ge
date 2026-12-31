// Quake III Arena's main menu (games/shooters_edge/games/q3/menu/q3_pages.hpp): the root in the
// game's words, SETUP and its pages, the controls and their defaults, the player page, a game
// option read from its setting and written back, rows dimmed until the console knows their name,
// the in-game page ESCAPE opens in an arena, Quake's campaign pages left out, and the figure and
// skin read off the packs' head pictures.
//
// ge:summary Tests Quake III Arena's menu table: its pages, game options, dimming, in-game page
// ge:keywords test q3-menu menu setup game-options in-game-page controls player-page dimmed
// ge:skill ui testing

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/hud/q3_roster.hpp"
#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace sm = shooters_edge::menu;

using namespace ge::ui;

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

// A 2 x 2 picture, 32 bits a pixel, uncompressed, its first row the top one.
std::vector<uint8_t> small_tga() {
  std::vector<uint8_t> t(18, 0);
  t[2] = 2, t[12] = 2, t[14] = 2, t[16] = 32, t[17] = 0x28;
  for (int i = 0; i < 4; ++i) t.insert(t.end(), {uint8_t(10 * i), 0, 200, 255});  // b g r a
  return t;
}

}  // namespace

TEST(the_adapter_hands_out_the_games_own_table) {
  const auto& a = shooters_edge::client::q3_adapter();
  // The game's pages, with the hook a mod's own menus take them over by.
  CHECK(a.menu(a).entries.data() == sm::q3_menu().entries.data());
  CHECK(a.menu(a).hosted != nullptr && sm::q3_menu().hosted == nullptr);
  CHECK(sm::q3_menu().game == "q3" && sm::q3_menu().in_level == "game");
}

TEST(the_root_and_the_in_game_page_read_in_the_games_words) {
  const sm::MenuTable& t = sm::q3_menu();
  const std::vector<std::string_view> root = {"SELECT GAME", "SINGLE PLAYER", "MULTIPLAYER",
                                              "SETUP",       "DEMOS",         "CINEMATICS",
                                              "TEAM ARENA",  "MODS",          "EXIT"};
  const std::vector<std::string_view> arena = {
      "START",       "ADD BOTS",      "REMOVE BOTS", "TEAM ORDERS", "SETUP",
      "SERVER INFO", "RESTART ARENA", "RESUME GAME", "LEAVE ARENA", "EXIT GAME"};
  CHECK(words(t, "main") == root);
  CHECK(words(t, "game") == arena);
  CHECK(words(t, "prefs").size() ==
        16);  // the crosshair style, lagometer, ruleset and save beside the game's own
}

TEST(team_arena_is_on_the_root_only_when_the_pack_is_installed) {
  const sm::MenuTable& t = sm::q3_menu();
  CHECK(item(sm::build_menu(t), "main", "pack_missionpack") == nullptr);
  const std::vector<std::string> packs = {"missionpack"};
  const Menu m = sm::build_menu(t, true, packs);
  const Item* ta = item(m, "main", "pack_missionpack");
  CHECK(ta != nullptr && ta->text == "TEAM ARENA");
  CHECK(sm::pack_row_folder("main", "pack_missionpack") == "missionpack");
  CHECK(sm::pack_row_folder("main", "mods").empty() && sm::pack_row_folder("x", "pack_a").empty());
  // Picked, it asks the window for the game again over the pack's folder.
  World w;
  sm::Host host{.console = &w.con, .table = &t};
  Menu menu = sm::build_menu(t, true, packs);
  CHECK(sm::apply_event({EventKind::activated, "main", "pack_missionpack"}, menu, host) ==
        sm::Outcome::pack);
}

TEST(every_row_s_page_and_door_exist_and_the_campaign_s_do_not) {
  const sm::MenuTable& t = sm::q3_menu();
  const Menu m = sm::build_menu(t);
  for (const sm::Entry& e : t.entries) {
    CHECK_MSG(m.page(e.page) != nullptr, std::string(e.page));
    if (!e.opens.empty()) CHECK_MSG(m.page(e.opens) != nullptr, std::string(e.opens));
    CHECK_MSG(e.page != "newgame" && e.page != "help", std::string(e.id));
    // SINGLE PLAYER is the game's own page of arenas: no new game, no saves.
    if (e.page == "single")
      CHECK_MSG(e.id != "new" && e.id != "load" && e.id != "save", std::string(e.id));
  }
  // The pages shared with Quake keep its rows: the match hosted, the picture.
  CHECK(item(m, "host", "start") != nullptr && item(m, "video", "vid_fullscreen") != nullptr);
  // Which of two renderers the classic look matches: this game had one, so the row is left out.
  CHECK(item(m, "video", "vid_ref") == nullptr && item(m, "video", "r_quality") != nullptr);
  CHECK(item(sm::build_menu(sm::classic_menu()), "video", "vid_ref") != nullptr);
  CHECK(item(m, "multi", "join") != nullptr);
  // The match hosted is one of the game's four types; Quake's rows for it are left out.
  const ge::ui::Item* type = item(m, "host", "g_gametype");
  CHECK(type != nullptr && type->text == "GAME TYPE");
  if (type != nullptr) {
    const std::vector<std::string> types = {"FREE FOR ALL", "TOURNAMENT", "TEAM DEATHMATCH",
                                            "CAPTURE THE FLAG"};
    CHECK(type->choices == types);
  }
  CHECK(item(m, "host", "deathmatch") == nullptr && item(m, "host", "teamplay") == nullptr);
  CHECK(item(m, "host", "skill") == nullptr && item(m, "host", "fraglimit") != nullptr);
  // No episodes to pick a level from: the map alone, offered whole while no files say more.
  CHECK(item(m, "host", "episode") == nullptr && item(m, "host", "level") == nullptr);
  CHECK(t.host_map != nullptr);
  const sm::Host none{};
  if (t.host_map != nullptr) CHECK(t.host_map(none, "q3dm1", *m.page("host")));
  CHECK(item(m, "main", "single")->opens == "single");
  CHECK(item(m, "single", "skirmish") != nullptr &&
        item(m, "single", "skirmish")->opens == "hostmap");
  CHECK(item(m, "multi", "host") != nullptr && item(m, "multi", "host")->opens == "hostmap");
  CHECK(item(m, "hostmap", "go") != nullptr && item(m, "hostmap", "go")->opens == "host");
}

TEST(customize_controls_lists_the_games_moves_and_reads_its_spellings) {
  World w;
  for (const char* b : {"showscores", "use", "gesture", "attack"}) w.con.add_button(b, "");
  w.command("weapon");
  w.con.add_command_synonym("+scores", "+showscores");
  w.con.add_command_synonym("+button2", "+use");
  w.con.add_command_synonym("+button3", "+gesture");
  w.con.execute("bind tab +scores; bind enter +button2; bind mouse3 +button3; bind 1 \"weapon 1\"");
  w.con.cvars().add({.name = "cg_autoswitch", .fallback = "1"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "controls");
  const Menu& m = g.main();
  // The game's four tabs, LOOK first; each page leads with every tab and lists its own moves.
  CHECK(m.top().id == "controls");
  for (const char* page : {"controls", "controls_move", "controls_shoot", "controls_misc"}) {
    CHECK_MSG(m.page(page) != nullptr, page);
    if (m.page(page) == nullptr) continue;
    CHECK(item(m, page, "tab:controls")->text == "LOOK" &&
          item(m, page, "tab:controls_move")->text == "MOVE" &&
          item(m, page, "tab:controls_shoot")->text == "SHOOT" &&
          item(m, page, "tab:controls_misc")->text == "MISC");
    CHECK(item(m, page, "keydefaults") != nullptr);  // DEFAULTS under every tab
  }
  CHECK(item(m, "controls", "c0")->text == "LOOK UP" &&
        item(m, "controls", "c4")->text == "ZOOM VIEW");
  CHECK(item(m, "controls", "c5") == nullptr);  // MOVE's
  CHECK(item(m, "controls_move", "c5")->text == "RUN / WALK");
  CHECK(item(m, "controls_shoot", "c18")->text == "GAUNTLET");
  CHECK(item(m, "controls_shoot", "c18")->choices[0] == "1" &&
        !item(m, "controls_shoot", "c18")->disabled);
  CHECK(item(m, "controls_shoot", "c26")->text == "BFG");
  CHECK(item(m, "controls_misc", "c27")->text == "SHOW SCORES");
  CHECK(item(m, "controls_misc", "c27")->choices[0] == "TAB");  // bound by the game's spelling
  CHECK(item(m, "controls_misc", "c28")->choices[0] == "ENTER");
  CHECK(item(m, "controls_misc", "c29")->text == "GESTURE");
  CHECK(item(m, "controls_misc", "c29")->choices[0] == "MOUSE3");
  CHECK(item(m, "controls_misc", "c31")->text == "CHAT - TEAM");
  CHECK(item(m, "controls_misc", "c32")->text == "CHAT - TARGET");
  CHECK(item(m, "controls_misc", "c33")->text == "CHAT - ATTACKER");
  CHECK(sm::controls_of(sm::q3_menu()).size() == 34);
  // A key the menu binds is ours; the move's keys under the game's spelling go with it.
  CHECK(sm::bind_command(sm::q3_menu(), "controls_misc", "c27") == "+showscores");
  CHECK(sm::bind_control(w.con, "+showscores", "f1"));
  CHECK(sm::bound_keys(w.con, "+showscores") == (std::vector<std::string>{"f1", "tab"}));
  sm::unbind_control(w.con, "+showscores");
  CHECK(sm::bound_keys(w.con, "+showscores").empty());
  // Quake's own list stays Quake's.
  CHECK(sm::controls_of(sm::classic_menu())[0].text == "ATTACK");
  // The weapon picked up in hand at once: a switch beside the mouse's.
  g.show(host, "input");
  CHECK(item(g.main(), "input", "cg_autoswitch")->on);
}

// The controls' own SET TO DEFAULTS: asked first, YES puts the keys and the mouse's settings back
// and returns to the controls; every other setting stays.
TEST(the_controls_defaults_ask_first_and_put_only_the_keys_and_mouse_back) {
  World w;
  w.con.cvars().add({.name = "sensitivity", .fallback = "5"});
  w.con.cvars().add({.name = "cg_drawFPS", .fallback = "0"});
  w.command("bind_defaults");
  w.con.execute("sensitivity 9; cg_drawFPS 1");
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  Menu m = sm::build_menu(sm::q3_menu());
  CHECK(m.open("controls") && m.focus("keydefaults"));
  MenuInput enter;
  enter.accept = true;
  for (const MenuEvent& e : m.input(enter)) sm::apply_event(e, m, host);
  CHECK(m.top().id == "keydefaults");
  sm::refresh(m, host);
  CHECK(item(m, "keydefaults", "ask")->text == "WARNING: This will reset all");
  sm::apply_event({.kind = EventKind::activated, .page = "keydefaults", .item = "reset"}, m, host);
  w.con.run();
  CHECK(w.ran == std::vector<std::string>{"bind_defaults"});
  CHECK(w.con.cvars().find("sensitivity")->value == "5");
  CHECK(w.con.cvars().find("cg_drawFPS")->value == "1");
  CHECK(m.top().id == "controls");
}

// PLAYER SETTINGS: the name typed on the page (written by ENTER or on leaving, never a key at a
// time), the rail's colour picked; SETUP's DEFAULTS asks first.
TEST(the_player_page_types_the_name_and_defaults_asks_first) {
  World w;
  w.con.cvars().add(
      {.name = "name", .fallback = "UnnamedPlayer", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "color1", .fallback = "4"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "setup");
  Menu& m = g.main();
  CHECK(item(m, "setup", "name")->kind == ItemKind::text);
  CHECK(item(m, "setup", "name")->entry == "UnnamedPlayer");
  CHECK(item(m, "setup", "color1")
            ->choices[static_cast<size_t>(item(m, "setup", "color1")->choice)] == "RED");
  // The name has the focus first: each key edits the words, the setting waits.
  MenuInput in;
  in.erase = true;
  for (int i = 0; i < 6; i++) g.update(in, false, host, 0.016);
  in = {};
  in.typed = "\"Visor";
  g.update(in, false, host, 0.016);
  CHECK(item(m, "setup", "name")->entry == "Unnamed\"Visor");
  CHECK(w.con.cvars().find("name")->value == "UnnamedPlayer");
  in = {};
  in.accept = true;
  g.update(in, false, host, 0.016);
  CHECK(w.con.cvars().find("name")->value == "UnnamedVisor");  // the console's quotes left out
  // Typed again and the page left: written on the way out.
  in = {};
  in.typed = "2";
  g.update(in, false, host, 0.016);
  in = {};
  in.back = true;
  g.update(in, false, host, 0.016);
  CHECK(w.con.cvars().find("name")->value == "UnnamedVisor2");
  // The rail's colour: GREEN writes 2.
  g.show(host, "setup");
  g.main().page("setup")->find("color1")->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "setup", .item = "color1"}, g.main(), host);
  CHECK(w.con.cvars().find("color1")->value == "2");
  // DEFAULTS opens its question; YES puts the settings back and the question closes.
  g.show(host, "options");
  CHECK(item(g.main(), "options", "defaults")->opens == "defaults");
  g.main().open("defaults");
  CHECK(g.main().page("defaults")->title == "SET TO DEFAULTS?");
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "defaults", .item = "reset"},
                        g.main(), host) == sm::Outcome::none);
  CHECK(w.con.cvars().find("color1")->value == "4");
  CHECK(g.main().top().id == "options");
}

TEST(a_game_option_is_its_setting_and_dims_until_it_is_known) {
  World w;
  w.con.cvars().add({.name = "cg_marks", .fallback = "1"});
  w.con.cvars().add({.name = "r_fastsky", .fallback = "0"});
  w.con.cvars().add({.name = "cg_drawcrosshair", .fallback = "4"});
  w.con.cvars().add({.name = "cg_brasstime", .fallback = "2500"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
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
  for (const char* c : {"team", "hostline", "disconnect", "kick", "quit"}) w.command(c);
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(g.open() && g.main().top().id == "game");
  w.con.execute("togglemenu");  // Escape's twin: closes it, and opens the same page
  g.update({}, false, host, 0.016);
  CHECK(!g.open());
  g.update({}, true, host, 0.016);
  g.update({.back = true}, false, host, 0.016);  // Escape on it: back to the arena
  CHECK(!g.open());
  w.con.execute("togglemenu");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.main().top().id == "game");
  const Menu& m = g.main();
  CHECK(!item(m, "game", "start")->disabled && !item(m, "game", "restart")->disabled);
  CHECK(!item(m, "game", "addbot")->disabled);  // the window's own server takes bots
  CHECK(item(m, "game", "orders")->disabled);
  // RESTART ARENA asks first; YES restarts the match on the window's own server.
  g.show(host, "restart");
  CHECK(g.main().top().id == "restart" && !item(m, "restart", "yes")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "restart", .item = "yes"}, g.main(),
                        host) == sm::Outcome::close);
  CHECK(w.ran.back() == "hostline map_restart");
  CHECK(item(m, "game", "removebots")->disabled);  // no bots to send away in this console
  // START's sides follow the match's type: no teams in a free for all, no free place in teams.
  shooters_edge::hud::q3_roster().game_type = 0;
  g.show(host, "team");
  sm::apply_event({.kind = EventKind::opened, .page = "team", .item = {}}, g.main(), host);
  CHECK(item(m, "team", "red")->disabled && item(m, "team", "blue")->disabled);
  CHECK(!item(m, "team", "free")->disabled && !item(m, "team", "spectator")->disabled);
  shooters_edge::hud::q3_roster().game_type = 3;
  sm::apply_event({.kind = EventKind::opened, .page = "team", .item = {}}, g.main(), host);
  CHECK(!item(m, "team", "red")->disabled && item(m, "team", "free")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "team", .item = "blue"}, g.main(),
                        host) == sm::Outcome::close);
  CHECK(w.ran.back() == "team blue");
  shooters_edge::hud::q3_roster() = {};
  // Out of an arena ESCAPE opens the root.
  g.hide();
  host.in_level = false;
  g.update({}, true, host, 0.016);
  CHECK(g.open() && g.main().top().id == "main");
  CHECK(g.auto_enhance());  // enhanced by itself as every other game
  // MODS there is lit and opens the games, where a game's mods are listed under it.
  CHECK(!item(g.main(), "main", "mods")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "main", .item = "mods"}, g.main(),
                        host) == sm::Outcome::games);
}

TEST(the_player_page_picks_a_figure_and_its_skin_from_the_packs_head_pictures) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"models/players/visor/icon_red.tga", {1}},
      {"models/players/visor/icon_default.tga", {1}},
      {"models/players/visor/icon_blue.tga", {1}},
      {"models/players/visor/head.md3", {1}},
      {"models/players/sarge/icon_default.tga", {1}},
      {"models/players/sarge/icon_krusade.jpg", {1}},
      {"models/players/sarge/icon_.tga", {1}},    // no skin named
      {"models/players/bare/lower.md3", {1}},     // no head picture: not offered
      {"models/players/icon_default.tga", {1}}};  // in no figure's folder
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);
  const std::vector<sm::Figure> figures = sm::q3_player_figures(sp);
  CHECK(figures.size() == 2 && figures[0].model == "sarge" && figures[1].model == "visor");
  CHECK(figures[0].skins == std::vector<std::string>({"default", "krusade"}));
  CHECK(figures[1].skins == std::vector<std::string>({"default", "blue", "red"}));

  const sm::FigureBook& book = sm::q3_figure_book();
  const auto bare = sm::split_look("visor", book);
  CHECK(bare.first == "visor" && bare.second == "default");
  CHECK(sm::split_look("", book).first == "sarge");
  CHECK(sm::split_look("visor/red", book).second == "red");

  World w;
  std::string model = "visor/blue";
  w.con.cvars().bind(
      {.name = "model", .fallback = "visor/blue", .kind = ge::console::CvarKind::text}, &model);
  std::string head, team, team_head;
  for (auto [name, at] : {std::pair{"headmodel", &head}, std::pair{"team_model", &team},
                          std::pair{"team_headmodel", &team_head}})
    w.con.cvars().bind({.name = name, .kind = ge::console::CvarKind::text}, at);
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  Menu m = sm::build_menu(sm::q3_menu());
  sm::refresh(m, host);
  const Item* figure = item(m, "setup", "model");
  const Item* skin = item(m, "setup", "figskin");
  CHECK(figure != nullptr && skin != nullptr);
  CHECK(figure->choices == std::vector<std::string>({"sarge", "visor"}) && figure->choice == 1);
  CHECK(skin->choices[static_cast<size_t>(skin->choice)] == "blue");
  m.open("setup");
  CHECK(m.focus("figskin"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(model == "visor/red");
  // The pick is the head and the team's figure too.
  CHECK(head == "visor/red" && team == "visor/red" && team_head == "visor/red");
  CHECK(m.focus("model"));
  MenuInput left;
  left.left = true;
  for (const MenuEvent& e : m.input(left)) sm::apply_event(e, m, host);
  CHECK(model == "sarge");  // a new figure in its first skin, written as the figure alone
}

// PLAYER MODEL: every figure in every skin by its head, the worn one shown; a head picked is worn
// as the figure, its head and the team's figure at once.
TEST(the_player_model_page_lists_every_figure_by_its_head_and_wears_the_one_picked) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"models/players/visor/icon_default.tga", {1}},
      {"models/players/visor/icon_red.tga", {1}},
      {"models/players/sarge/icon_default.tga", {1}},
      {"models/players/sarge/icon_krusade.tga", {1}}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);
  World w;
  std::string model, head, team, team_head, player;
  w.con.cvars().bind(
      {.name = "model", .fallback = "visor/red", .kind = ge::console::CvarKind::text}, &model);
  w.con.cvars().bind(
      {.name = "name", .fallback = "^1Big^7 Bad\x01", .kind = ge::console::CvarKind::text},
      &player);
  for (auto [name, at] : {std::pair{"headmodel", &head}, std::pair{"team_model", &team},
                          std::pair{"team_headmodel", &team_head}})
    w.con.cvars().bind({.name = name, .kind = ge::console::CvarKind::text}, at);
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  Menu m = sm::build_menu(sm::q3_menu());
  sm::refresh(m, host);
  CHECK(m.open("setup") && m.focus("playermodel"));
  MenuInput enter;
  enter.accept = true;
  for (const MenuEvent& e : m.input(enter)) sm::apply_event(e, m, host);
  sm::refresh(m, host);
  CHECK(m.top().id == "playermodel");
  const sm::Q3BotsShown& shown = sm::q3_models_shown();
  CHECK(shown.picked == "visor/red" && !shown.names);
  // The player's name along the bottom, its colour marks and what cannot be printed dropped.
  CHECK(shown.player == "Big Bad");
  CHECK(item(m, "playermodel", "pick1")->text == "sarge" &&
        item(m, "playermodel", "pick2")->text == "sarge/krusade" &&
        item(m, "playermodel", "pick4")->text == "visor/red");
  CHECK(item(m, "playermodel", "pick5")->disabled && item(m, "playermodel", "next")->disabled);
  sm::apply_event({.kind = EventKind::activated, .page = "playermodel", .item = "pick2"}, m, host);
  CHECK(model == "sarge/krusade" && head == model && team == model && team_head == model);
  CHECK(shown.picked == "sarge/krusade");
}

TEST(the_player_page_shows_the_figures_own_head_picture) {
  const sm::FigureBook& book = sm::q3_figure_book();
  CHECK(book.picture != nullptr);
  if (book.picture == nullptr) return;
  CHECK(book.picture("visor", "red") == "models/players/visor/icon_red");
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"models/players/visor/icon_red.tga", small_tga()},
      {"models/players/visor/icon_default.tga", {1}}};  // damaged: no picture
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);
  const std::vector<uint8_t> palette(768, 0);
  sm::PlayerView view;
  view.set_files(&sp, palette);
  sm::FigureLook look;
  look.picture = book.picture("visor", "red");
  view.set_look(look);
  CHECK(view.still() && view.ready());
  const ge::ui::Image* pic = view.picture(300, 400);  // at its own size, whatever the place
  CHECK(pic != nullptr && pic->width == 2 && pic->height == 2);
  CHECK(pic->rgba[0] == 200 && pic->rgba[3] == 255);  // red first, as the screen takes it
  look.picture = book.picture("visor", "default");
  view.set_look(look);
  CHECK(!view.ready() && view.picture(300, 400) == nullptr);
}

// SPECIFY SERVER: the address and the port typed, FIGHT joins there; with no address it waits.
TEST(specify_joins_the_server_at_the_address_typed) {
  World w;
  w.command("connect");
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "specify");
  Menu& m = g.main();
  CHECK(item(m, "multi", "specify") != nullptr && item(m, "multi", "specify")->opens == "specify");
  const Item* port = item(m, "specify", "port");
  CHECK(port != nullptr && port->kind == ItemKind::text && port->entry == "27960");
  const ge::ui::MenuEvent fight{.kind = EventKind::activated, .page = "specify", .item = "fight"};
  CHECK(sm::apply_event(fight, m, host) == sm::Outcome::none);
  CHECK(w.ran.empty());
  // Typed through the menu's own input: the address has the focus first.
  MenuInput in;
  in.typed = "arena.example";
  g.update(in, false, host, 0.016);
  CHECK(item(m, "specify", "address")->entry == "arena.example");
  CHECK(sm::apply_event(fight, m, host) == sm::Outcome::close);
  CHECK(w.ran.size() == 1 && w.ran[0] == "connect arena.example:27960");
}
