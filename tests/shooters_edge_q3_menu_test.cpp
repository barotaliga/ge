// Quake III Arena's main menu (games/shooters_edge/q3/menu/q3_pages.hpp): the root in the game's
// words, SETUP and its pages, a game option read from its setting and written back (one of them
// inverted), rows dimmed until the console knows their name, the in-game page ESCAPE opens in an
// arena and what its rows run, Quake's campaign pages left out, and the player page's figure and
// skin read off the packs' head pictures and written to the model setting.
//
// ge:summary Tests Quake III Arena's menu table: its pages, game options, dimming, in-game page
// ge:keywords test q3-menu menu setup game-options in-game-page team-page dimmed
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
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "shooters_edge/q3/client/q3_adapter.hpp"
#include "shooters_edge/q3/hud/q3_roster.hpp"
#include "shooters_edge/q3/menu/q3_figures.hpp"
#include "shooters_edge/q3/menu/q3_look.hpp"
#include "shooters_edge/q3/menu/q3_pages.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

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
  CHECK(words(t, "prefs").size() == 13);  // the game's eleven, the lagometer, back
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
  CHECK(sm::controls_of(sm::q3_menu()).size() == 32);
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
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  host.in_level = true;
  g.update({}, true, host, 0.016);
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
  CHECK(!g.auto_enhance());  // classic enhance reads the palette games: this start runs none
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

// A 2 x 2 picture, 32 bits a pixel, uncompressed, its first row the top one.
std::vector<uint8_t> small_tga() {
  std::vector<uint8_t> t(18, 0);
  t[2] = 2, t[12] = 2, t[14] = 2, t[16] = 32, t[17] = 0x28;
  for (int i = 0; i < 4; ++i) t.insert(t.end(), {uint8_t(10 * i), 0, 200, 255});  // b g r a
  return t;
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

// CHOOSE LEVEL: the single-player arenas by tier, a tier past the first level not yet won shut,
// FIGHT starts the one picked to its score.
TEST(choose_level_walks_the_tiers_and_fights_the_arena_picked) {
  std::string list = "{ map q3dm0 special training type single fraglimit 5 bots crash }\n";
  for (int i = 1; i <= 5; i++)
    list += "{ map q3dm" + std::to_string(i) + " type \"single ffa\" fraglimit " +
            std::to_string(10 + i) + " bots \"ranger phobos\" }\n";
  list += "{ map q3ctf1 type ctf }\n{ map q3tourney6 special final type single }\n";
  // One bot list naming Ranger's figure in a skin the files lack (its head falls back to the
  // figure's first skin), and the heads the files hold.
  const std::string bots = "{ name Ranger model ranger/red }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/arenas.txt", std::vector<uint8_t>(list.begin(), list.end())},
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"models/players/ranger/icon_default.tga", {0}},
      {"models/players/sarge/icon_krusade.tga", {0}}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);

  World w;
  w.con.cvars().add({.name = "name", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "model", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("name", "^1Vis^7or", ge::console::Source::local);
  w.con.cvars().set("model", "sarge/krusade", ge::console::Source::local);
  w.command("map");
  w.command("sv");
  w.command("hostspmap");
  // The ladder's record: nothing won yet (the training is level 4, after the tier's four).
  w.con.cvars().add({.name = "g_spScores1", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "ui_spSelection", .kind = ge::console::CvarKind::text});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  g.show(host, "single");
  Menu& m = g.main();
  Item* tier = m.page("single")->find("tier");
  Item* map = m.page("single")->find("map");
  CHECK(tier != nullptr && map != nullptr);
  if (tier == nullptr || map == nullptr) return;
  // Whole tiers only: the fifth arena of a tier not filled is left out.
  CHECK(tier->choices == std::vector<std::string>({"TRAINING", "TIER 1", "FINAL"}));
  CHECK(tier->choice == 0);  // it opens on the first level not won: the training
  CHECK(map->choices == std::vector<std::string>({"q3dm0"}));
  CHECK(item(m, "single", "score")->choices[0] == "5");
  CHECK(item(m, "single", "bots")->choices[0] == "CRASH" && !item(m, "single", "bots")->disabled);
  CHECK(w.con.cvars().find("ui_spSelection")->value == "-4");

  // The tier after it is shut until the training is won.
  tier->choice = 1;
  sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "tier"}, m, host);
  CHECK(map->choices == std::vector<std::string>({"ACCESS DENIED"}) && map->disabled);
  CHECK(item(m, "single", "fight")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "fight"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran.empty());

  // The training won: the tier opens, its four arenas, the first picked; then its third.
  w.con.cvars().set("g_spScores1", "\\l4\\1", ge::console::Source::local);
  CHECK(sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "tier"}, m, host) ==
        sm::Outcome::none);
  CHECK(!item(m, "single", "fight")->disabled);
  CHECK(map->choices == std::vector<std::string>({"q3dm1", "q3dm2", "q3dm3", "q3dm4"}));
  map->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "map"}, m, host);
  CHECK(item(m, "single", "score")->choices[0] == "13");
  CHECK(item(m, "single", "bots")->choices[0] == "RANGER PHOBOS");
  CHECK(w.con.cvars().find("ui_spSelection")->value == "2");
  // The game's own layout: the tier's arenas as pictures by name, the arrows to the tiers beside.
  CHECK(item(m, "single", "arena1")->text == "q3dm1" &&
        item(m, "single", "arena4")->text == "q3dm4");
  CHECK(!item(m, "single", "prev")->disabled && !item(m, "single", "next")->disabled);
  const auto press = [&](const char* id) {
    return sm::apply_event({.kind = EventKind::activated, .page = "single", .item = id}, m, host);
  };
  CHECK(press("arena2") == sm::Outcome::none);
  CHECK(map->choice == 1 && w.con.cvars().find("ui_spSelection")->value == "1");
  press("prev");  // the training: one picture, no arrow further left
  CHECK(w.con.cvars().find("ui_spSelection")->value == "-4");
  CHECK(item(m, "single", "arena1")->text == "q3dm0" && item(m, "single", "arena2")->text.empty());
  CHECK(item(m, "single", "arena2")->disabled && item(m, "single", "prev")->disabled);
  CHECK(sm::q3_levels_shown().set == -1 && !sm::q3_levels_shown().shut);
  press("next");
  press("arena3");
  CHECK(w.con.cvars().find("ui_spSelection")->value == "2");
  CHECK(sm::q3_levels_shown().title.starts_with("Q3DM3: "));
  // The arena's bots by head (Phobos is in no list: no head), the player by name and head.
  using Heads = std::vector<std::pair<std::string, std::string>>;
  const Heads heads = {{"models/players/ranger/icon_default", "RANGER"}, {"", "PHOBOS"}};
  CHECK(sm::q3_levels_shown().opponents == heads);
  CHECK(sm::q3_levels_shown().player_head == "models/players/sarge/icon_krusade");
  CHECK(item(m, "single", "player")->text == "Visor");
  CHECK(item(m, "single", "player")->opens == "setup");
  // The look's marks: the third arena won at skill 1, then at 4 too; the medals counted.
  w.con.cvars().add({.name = "g_spScores4", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "g_spAwards", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("g_spScores1", "\\l4\\1\\l2\\1", ge::console::Source::local);
  w.con.cvars().set("g_spScores4", "\\l2\\1", ge::console::Source::local);
  w.con.cvars().set("g_spAwards", "\\a1\\3\\a4\\250", ge::console::Source::local);
  sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "map"}, m, host);
  CHECK(sm::q3_levels_shown().won_at == std::vector<int>({0, 0, 4, 0}));
  CHECK(sm::q3_levels_shown().medals[1] == 3 && sm::q3_levels_shown().medals[4] == 200);
  CHECK(sm::q3_medal_count(1).empty() && sm::q3_medal_count(2500) == "2k");
  // FIGHT asks the bots' skill first: DIFFICULTY lights the skill kept, a pick lights another,
  // and its FIGHT starts the arena picked (`menu_own fight` reads `ui_spSelection`).
  CHECK(item(m, "single", "fight")->opens == "skill");
  CHECK(m.page("skill") != nullptr && m.page("skill")->title == "DIFFICULTY");
  w.con.cvars().add({.name = "g_spSkill", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("g_spSkill", "2", ge::console::Source::local);
  m.open("skill");
  sm::refresh(m, host);
  CHECK(item(m, "skill", "skill2")->on && !item(m, "skill", "skill4")->on);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "skill", .item = "skill4"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.con.cvars().find("g_spSkill")->value == "4");
  CHECK(item(m, "skill", "skill4")->on && !item(m, "skill", "skill2")->on);
  // NIGHTMARE! alone is picked with its own sound, as the game's.
  const sm::Entry* nightmare = sm::find_entry("skill", "skill5", sm::q3_menu());
  CHECK(nightmare != nullptr && nightmare->sound == "misc/nightmare.wav");
  CHECK(sm::find_entry("skill", "skill4", sm::q3_menu())->sound.empty());
  w.command("menu_own");
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "skill", .item = "fight"}, m,
                        host) == sm::Outcome::close);
  CHECK(w.ran == std::vector<std::string>({"menu_own fight"}));

  // RESET asks first; YES starts the ladder over and goes back to the levels.
  CHECK(item(m, "single", "reset") != nullptr && item(m, "single", "reset")->opens == "spreset");
  w.command("popmenu");
  w.ran.clear();
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "spreset", .item = "yes"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"menu_own newgame", "popmenu"}));
  w.ran.clear();

  // With no arena lists the page offers none and FIGHT waits.
  sm::Host bare{.console = &w.con, .table = &sm::q3_menu()};
  sm::refresh(m, bare);
  CHECK(tier->disabled && map->disabled && item(m, "single", "fight")->disabled);
  w.ran.clear();
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "fight"}, m,
                        bare) == sm::Outcome::none);
  CHECK(w.ran.empty());
}

// ADD BOTS: a bot by name from the packs' lists, its skill in the game's words and its side; ACCEPT
// adds it and the page stays.
TEST(add_bots_adds_the_bot_picked_at_its_skill_and_side) {
  const std::string bots = "{ name Sarge aifile bots/sarge_c.c }\n{ name \"anarki\" }\n";
  const std::string more = "{ name Klesk }\n{ name SARGE }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"scripts/extra.bot", std::vector<uint8_t>(more.begin(), more.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);

  World w;
  w.command("hostline");  // the bots join the server this machine started
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(!item(g.main(), "game", "addbot")->disabled);
  CHECK(item(g.main(), "game", "addbot")->opens == "addbots");
  g.show(host, "addbots");
  Menu& m = g.main();
  Item* bot = m.page("addbots")->find("bot");
  CHECK(bot != nullptr);
  if (bot == nullptr) return;
  CHECK(bot->choices == std::vector<std::string>({"anarki", "Klesk", "Sarge"}));
  CHECK(item(m, "addbots", "skill")
            ->choices[static_cast<size_t>(item(m, "addbots", "skill")->choice)] == "BRING IT ON");
  CHECK(item(m, "addbots", "side")->choices == std::vector<std::string>({"FREE"}));
  CHECK(!item(m, "addbots", "side")->disabled);
  // A game with no teams: the bot joins free; ACCEPT adds it and the page stays.
  bot->choice = 1;
  m.page("addbots")->find("skill")->choice = 4;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "addbots", .item = "accept"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"hostline addbot Klesk 5 FREE"}));
  w.ran.clear();
  // A team game offers the two sides.
  w.con.cvars().add({.name = "g_gametype", .fallback = "3"});
  sm::refresh(m, host);
  CHECK(item(m, "addbots", "side")->choices == std::vector<std::string>({"RED", "BLUE"}));
  m.page("addbots")->find("side")->choice = 1;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "addbots", .item = "accept"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"hostline addbot Klesk 5 BLUE"}));
  // With no lists the page has no bot to add.
  sm::Host bare{.console = &w.con, .table = &sm::q3_menu()};
  sm::refresh(m, bare);
  CHECK(bot->disabled && item(m, "addbots", "accept")->disabled);
}

// REMOVE BOTS lists the joined match's bots by label (two of one name told apart) and DELETE sends
// the one picked away; TEAM ORDERS offers Everyone and the bots on the player's side, the orders of
// the game type, and says the order in the bots' words.
TEST(remove_bots_and_team_orders_read_the_match_joined) {
  namespace hud = shooters_edge::hud;
  hud::Q3Roster& roster = hud::q3_roster();
  roster.own_slot = 0;
  roster.game_type = 4;
  roster.players = {{.name = "^1Me", .slot = 0, .team = 1},
                    {.name = "^4Sarge", .slot = 2, .team = 1, .bot_skill = 3},
                    {.name = "Sarge", .slot = 5, .team = 2, .bot_skill = 4},
                    {.name = "Major Lee", .slot = 6, .team = 1, .bot_skill = 2}};
  CHECK(hud::q3_roster_bots(roster) == std::vector<std::string>({"Sarge", "Sarge#2", "MajorLee"}));
  CHECK(hud::q3_roster_bots(roster, 1) == std::vector<std::string>({"Sarge", "MajorLee"}));
  CHECK(hud::q3_roster_slot(roster, "Sarge#2") == 5 && hud::q3_roster_slot(roster, "Doom") == -1);
  CHECK(hud::q3_order_line(roster, "MajorLee", "GETENEMYFLAG") == "Major Lee get enemy flag");
  CHECK(hud::q3_order_line(roster, "Everyone", "FollowMe") == "Everyone follow me");
  CHECK(hud::q3_order_line(roster, "Sarge", "IRelinquishCommand") == "i stop being the leader");
  CHECK(hud::q3_order_line(roster, "Sarge", "Dance").empty());

  World w;
  for (const char* c : {"kickbot", "teamorder"}) w.command(c);
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(!item(g.main(), "game", "removebots")->disabled);
  CHECK(!item(g.main(), "game", "orders")->disabled);
  g.show(host, "removebots");
  Menu& m = g.main();
  CHECK(item(m, "removebots", "bot")->choices ==
        std::vector<std::string>({"Sarge", "Sarge#2", "MajorLee"}));
  m.page("removebots")->find("bot")->choice = 1;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "removebots", .item = "delete"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"kickbot Sarge#2"}));
  w.ran.clear();

  g.show(host, "orders");
  CHECK(item(m, "orders", "who")->choices ==
        std::vector<std::string>({"Everyone", "Sarge", "MajorLee"}));
  CHECK(
      item(m, "orders", "order")->choices ==
      std::vector<std::string>({"I Am the Leader", "Defend the Base", "Follow Me", "Get Enemy Flag",
                                "Camp Here", "Report", "I Relinquish Command"}));
  m.page("orders")->find("who")->choice = 2;
  m.page("orders")->find("order")->choice = 3;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "orders", .item = "give"}, m,
                        host) == sm::Outcome::close);
  CHECK(w.ran == std::vector<std::string>({"teamorder MajorLee GetEnemyFlag"}));
  // A team game roams; a free for all, or a player watching, has no orders to give.
  roster.game_type = 3;
  CHECK(hud::q3_order_names(3) ==
        std::vector<std::string>({"I Am the Leader", "Follow Me", "Roam", "Camp Here", "Report",
                                  "I Relinquish Command"}));
  roster.players[0].team = 3;
  sm::refresh(m, host);
  CHECK(item(m, "game", "orders")->disabled);
  roster.game_type = 0;
  roster.players[0].team = 0;
  sm::refresh(m, host);
  CHECK(item(m, "game", "orders")->disabled);
  roster = {};
  sm::refresh(m, host);
  CHECK(item(m, "game", "removebots")->disabled);
}

// GAME SERVER's limits follow the game type: a flag game ends on captures, a team game has
// friendly fire, and START hands on only the rows the type plays by.
TEST(game_server_offers_the_limits_of_the_game_type_picked) {
  World w;
  w.command("sv");
  w.command("map");
  ge::console::Cvars server(true);
  for (const char* name :
       {"fraglimit", "timelimit", "capturelimit", "g_friendlyfire", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  server.find("capturelimit")->value = "8";
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .server = &server, .maps = {"q3ctf1"}, .table = &sm::q3_menu()};
  g.show(host, "host");
  Menu& m = g.main();
  // A free for all: frags end it; no captures, no teammates.
  CHECK(!item(m, "host", "fraglimit")->disabled);
  CHECK(item(m, "host", "capturelimit")->disabled && item(m, "host", "g_friendlyfire")->disabled);
  CHECK(item(m, "host", "capturelimit")->text == "CAPTURE LIMIT");
  CHECK(item(m, "host", "capturelimit")->choice == 5);  // the server's eight
  // A team deathmatch: friendly fire too.
  m.page("host")->find("g_gametype")->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "host", .item = "g_gametype"}, m, host);
  CHECK(!item(m, "host", "fraglimit")->disabled && !item(m, "host", "g_friendlyfire")->disabled);
  CHECK(item(m, "host", "capturelimit")->disabled);
  // Capture the flag: captures in place of frags.
  m.page("host")->find("g_gametype")->choice = 3;
  sm::apply_event({.kind = EventKind::changed, .page = "host", .item = "g_gametype"}, m, host);
  CHECK(item(m, "host", "fraglimit")->disabled);
  CHECK(!item(m, "host", "capturelimit")->disabled && !item(m, "host", "g_friendlyfire")->disabled);
  m.page("host")->find("g_friendlyfire")->on = true;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "host", .item = "start"}, m, host) ==
        sm::Outcome::close);
  const auto ran = [&](std::string_view line) {
    return std::find(w.ran.begin(), w.ran.end(), line) != w.ran.end();
  };
  CHECK(ran("sv g_gametype 4") && ran("sv capturelimit 8") && ran("sv g_friendlyfire 1"));
  CHECK(!ran("sv fraglimit 0"));
  CHECK(!w.ran.empty() && w.ran.back() == "map q3ctf1");
}

// Each game type keeps its own limits: GAME SERVER shows what a type kept when it is picked or
// the page opens, and keeps what is picked for it.
TEST(game_server_keeps_each_game_types_own_limits) {
  World w;
  w.command("sv");
  w.command("map");
  for (const auto& [name, value] : {std::pair{"ui_ffa_fraglimit", "20"},
                                    {"ui_ffa_timelimit", "0"},
                                    {"ui_tourney_fraglimit", "0"},
                                    {"ui_tourney_timelimit", "15"},
                                    {"ui_team_fraglimit", "0"},
                                    {"ui_team_timelimit", "20"},
                                    {"ui_team_friendly", "1"},
                                    {"ui_ctf_capturelimit", "8"},
                                    {"ui_ctf_timelimit", "30"},
                                    {"ui_ctf_friendly", "0"}})
    w.con.cvars().add({.name = name, .fallback = value});
  ge::console::Cvars server(true);
  for (const char* name :
       {"fraglimit", "timelimit", "capturelimit", "g_friendlyfire", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .server = &server, .maps = {"q3dm1"}, .table = &sm::q3_menu()};
  g.show(host, "host");
  Menu& m = g.main();
  const auto shown = [&m](const char* row) {
    const ge::ui::Item* it = item(m, "host", row);
    return it->choices[static_cast<size_t>(it->choice)];
  };
  const auto pick = [&](const char* row, int choice) {
    m.page("host")->find(row)->choice = choice;
    sm::apply_event({.kind = EventKind::changed, .page = "host", .item = row}, m, host);
  };
  // A free for all opens on its own 20 frags, though the server has none.
  CHECK(shown("fraglimit") == "20" && shown("timelimit") == "NONE");
  // A tournament: no frags, 15 minutes; 20 picked is kept for it.
  pick("g_gametype", 1);
  CHECK(shown("fraglimit") == "NONE" && shown("timelimit") == "15 MIN");
  pick("timelimit", 4);
  CHECK(w.con.cvars().find("ui_tourney_timelimit")->value == "20");
  // A team game: its own 20 minutes, friendly fire on.
  pick("g_gametype", 2);
  CHECK(shown("timelimit") == "20 MIN" && item(m, "host", "g_friendlyfire")->on);
  pick("g_gametype", 3);  // capture the flag: eight captures, half an hour, no friendly fire
  CHECK(shown("capturelimit") == "8" && shown("timelimit") == "30 MIN");
  CHECK(!item(m, "host", "g_friendlyfire")->on);
  pick("g_gametype", 1);  // back to the tournament: what was picked for it
  CHECK(shown("timelimit") == "20 MIN");
  CHECK(w.con.cvars().find("ui_ffa_fraglimit")->value == "20");  // never touched
}

// GAME SERVER's BOTS: the skill and the eleven places beside the player's, the arena's own bots
// at first (open places to the eighth, the rest shut), a team game's sides by halves; START hands
// the game's own server the lines that seat them once the map is up.
// SELECT BOT: ENTER on a place opens the bots by head with the place's own picked and the
// others' marked seated; a head picked and ACCEPT seat it there and go back.
TEST(select_bot_seats_a_places_bot_picked_by_its_head) {
  const std::string bots =
      "{ name Sarge }\n{ name Grunt }\n{ name Major }\n{ name Visor }\n{ name Anarki }\n";
  const std::string arenas = "{ map \"q3dm1\" bots \"anarki sarge\" type \"ffa\" }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"scripts/arenas.txt", std::vector<uint8_t>(arenas.begin(), arenas.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);
  World w;
  for (const char* name : {"sv", "map", "hostdedicated", "stopdedicated"}) w.command(name);
  ge::console::Cvars server(true);
  for (const char* name : {"fraglimit", "timelimit", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con,
                .server = &server,
                .maps = {"q3dm1"},
                .table = &sm::q3_menu(),
                .files = &sp};
  g.show(host, "host");
  Menu& m = g.main();
  m.open("hostbots");
  sm::apply_event({.kind = EventKind::opened, .page = "hostbots", .item = ""}, m, host);
  Page& places = *m.page("hostbots");
  for (size_t i = 0; i < places.items.size(); i++)
    if (places.items[i].id == "slot1") places.focus = static_cast<int>(i);
  CHECK(item(m, "hostbots", "slot1")->opens == "selectbot");
  MenuInput in;
  in.accept = true;
  g.update(in, false, host, 0.016);
  CHECK(m.top().id == "selectbot");
  CHECK(m.top().title == "SELECT BOT");
  CHECK(item(m, "selectbot", "pick1")->text == "Anarki");
  CHECK(item(m, "selectbot", "pick5")->text == "Visor");
  CHECK(item(m, "selectbot", "pick6")->text.empty() && item(m, "selectbot", "pick6")->disabled);
  CHECK(item(m, "selectbot", "prev")->disabled && item(m, "selectbot", "next")->disabled);
  const sm::Q3BotsShown& shown = sm::q3_bots_shown();
  CHECK(shown.picked == "Anarki");
  CHECK(shown.seated == std::vector<std::string>{"Sarge"});
  CHECK(shown.heads.size() == 16 && shown.heads[2].second == "Major");
  sm::apply_event({.kind = EventKind::activated, .page = "selectbot", .item = "pick3"}, m, host);
  CHECK(shown.picked == "Major" && !item(m, "selectbot", "accept")->disabled);
  sm::apply_event({.kind = EventKind::activated, .page = "selectbot", .item = "accept"}, m, host);
  CHECK(m.top().id == "hostbots");
  const Item* first = item(m, "hostbots", "slot1");
  CHECK(first->choices[static_cast<size_t>(first->choice)] == "Major");
}

TEST(game_server_seats_bots_by_name_skill_and_side) {
  const std::string bots =
      "{ name Sarge }\n{ name Grunt }\n{ name Major }\n{ name Visor }\n{ name Anarki }\n";
  const std::string arenas =
      "{ map \"q3dm1\" bots \"anarki sarge\" type \"ffa\" }\n"
      "{ map \"q3ctf1\" type \"team ctf\" }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"scripts/arenas.txt", std::vector<uint8_t>(arenas.begin(), arenas.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);

  World w;
  for (const char* name : {"sv", "map", "hostdedicated", "stopdedicated"}) w.command(name);
  ge::console::Cvars server(true);
  for (const char* name : {"fraglimit", "timelimit", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con,
                .server = &server,
                .maps = {"q3dm1", "q3ctf1"},
                .table = &sm::q3_menu(),
                .files = &sp};
  g.show(host, "host");
  Menu& m = g.main();
  CHECK(item(m, "host", "sv_bots") == nullptr);  // Quake's count of bots gives way
  CHECK(item(m, "host", "hostbots") != nullptr && item(m, "host", "hostbots")->opens == "hostbots");
  const auto pick = [&](std::string_view id) {
    const Item* it = item(m, "hostbots", id);
    return it == nullptr || it->choice < 0 ? std::string()
                                           : it->choices[static_cast<size_t>(it->choice)];
  };
  // A free for all on q3dm1: its own two bots, open places to the eighth, the rest shut.
  sm::apply_event({.kind = EventKind::opened, .page = "hostbots", .item = ""}, m, host);
  CHECK(pick("botskill") == "BRING IT ON");
  CHECK(pick("slot1") == "Anarki" && pick("slot2") == "Sarge");
  CHECK(pick("slot3") == "OPEN" && pick("slot7") == "OPEN" && pick("slot8") == "----");
  CHECK(item(m, "hostbots", "slot1")->text == "PLAYER 2");
  CHECK(item(m, "hostbots", "slot11")->text == "PLAYER 12");
  // A place picked stays while the match stands; START hands the server the lines.
  Item* third = m.page("hostbots")->find("slot3");
  third->choice = static_cast<int>(
      std::find(third->choices.begin(), third->choices.end(), "Major") - third->choices.begin());
  m.page("hostbots")->find("botskill")->choice = 3;
  sm::refresh(m, host);
  CHECK(pick("slot3") == "Major");
  m.page("host")->find("server")->choice = 1;  // the game's own server program
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "host", .item = "start"}, m, host) ==
        sm::Outcome::close);
  CHECK(!w.ran.empty());
  if (w.ran.empty()) return;
  CHECK_MSG(w.ran.back().starts_with("hostdedicated q3dm1 "), w.ran.back());
  CHECK_MSG(w.ran.back().ends_with(
                " sv_mapstart \"kick allbots;addbot Anarki 4;addbot Sarge 4;addbot Major 4\""),
            w.ran.back());
  // Capture the flag: the game's own bots a side, the last place of each shut; sides by halves.
  m.page("host")->find("g_gametype")->choice = 3;
  sm::apply_event({.kind = EventKind::changed, .page = "host", .item = "g_gametype"}, m, host);
  sm::apply_event({.kind = EventKind::opened, .page = "hostbots", .item = ""}, m, host);
  CHECK(pick("slot1") == "Grunt" && pick("slot2") == "Major" && pick("slot3") == "----");
  CHECK(pick("slot6") == "Sarge" && pick("slot8") == "Major" && pick("slot9") == "----");
  CHECK(item(m, "hostbots", "slot5")->text == "BLUE PLAYER 6");
  CHECK(item(m, "hostbots", "slot6")->text == "RED PLAYER 7");
  w.ran.clear();
  sm::apply_event({.kind = EventKind::activated, .page = "host", .item = "start"}, m, host);
  CHECK(!w.ran.empty());
  if (w.ran.empty()) return;
  CHECK_MSG(w.ran.back().find("addbot Grunt 4 blue;addbot Major 4 blue;addbot Sarge 4 red") !=
                std::string::npos,
            w.ran.back());
}

// CINEMATICS: the logo and the opening film always, a tier's film once its tier is won, the
// closing film once the final is; a film plays over the page, which stays open beneath it.
TEST(cinematics_lights_the_films_seen_and_plays_one_over_the_page) {
  World w;
  w.command("cinematic");
  w.con.cvars().add({.name = "g_spVideos", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("g_spVideos", "\\tier1\\1\\tier3\\1", ge::console::Source::local);
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "cinematics");
  Menu& m = g.main();
  CHECK(item(m, "main", "cinematics") != nullptr &&
        item(m, "main", "cinematics")->opens == "cinematics");
  CHECK(m.page("cinematics") != nullptr && m.page("cinematics")->title == "CINEMATICS");
  sm::refresh(m, host);
  CHECK(!item(m, "cinematics", "idlogo")->disabled && !item(m, "cinematics", "intro")->disabled);
  CHECK(!item(m, "cinematics", "tier1")->disabled && item(m, "cinematics", "tier2")->disabled);
  CHECK(!item(m, "cinematics", "tier3")->disabled && item(m, "cinematics", "end")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "cinematics", .item = "tier3"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"cinematic tier3.roq"}));
  // Opened by name from the console, as `ui_cinematics` does.
  g.show(host, "main");
  w.con.execute("pushmenu cinematics");
  g.update(MenuInput{}, false, host, 0.016);
  CHECK_MSG(g.main().top().id == "cinematics", g.main().top().id);
  // The closing film is the final arena's, kept as the eighth tier.
  Page shown = *m.page("cinematics");
  sm::q3_fill_cinematics("\\tier8\\1", shown);
  CHECK(!shown.find("end")->disabled && shown.find("tier1")->disabled);
}

TEST(load_config_runs_a_file_found_and_save_config_writes_one_by_name) {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "se_q3_menu_config_pages";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "Mine.CFG") << "set color1 7\n";
  std::ofstream(dir / "notes.txt") << "not a config\n";
  World w;
  w.con.set_search_path({dir});
  w.con.cvars().add({.name = "color1", .fallback = "4"});
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"default.cfg", {'/', '/'}}, {"mine.cfg", {'/', '/'}}, {"scripts/deep.cfg", {1}}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);
  // The folders' configs and the packs' top ones, each once (the folder's spelling), in name order.
  const std::vector<std::string> found = sm::config_files(w.con, &sp);
  CHECK((found == std::vector<std::string>{"default.cfg", "Mine.CFG"}));

  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  g.show(host, "options");
  Menu& m = g.main();
  CHECK(item(m, "options", "loadconfig")->opens == "loadconfig");
  CHECK(item(m, "options", "saveconfig")->opens == "saveconfig");
  CHECK(!item(m, "options", "loadconfig")->disabled);
  // LOAD CONFIG lists them as it opens; ENTER on one runs it and goes back.
  m.open("loadconfig");
  sm::apply_event({.kind = EventKind::opened, .page = "loadconfig", .item = {}}, m, host);
  CHECK(m.page("loadconfig")->title == "LOAD CONFIG");
  CHECK(item(m, "loadconfig", "cfg:Mine.CFG") != nullptr &&
        item(m, "loadconfig", "none") == nullptr);
  CHECK(m.page("loadconfig")->items.back().kind == ItemKind::back);
  sm::apply_event({.kind = EventKind::activated, .page = "loadconfig", .item = "cfg:Mine.CFG"}, m,
                  host);
  w.con.run();
  CHECK(w.con.cvars().find("color1")->value == "7");
  CHECK(m.top().id == "options");
  // With no files, the page says so.
  sm::fill_load_config(*m.page("loadconfig"), {});
  CHECK(item(m, "loadconfig", "none") != nullptr &&
        item(m, "loadconfig", "cfg:Mine.CFG") == nullptr);
  // SAVE CONFIG: nothing typed writes nothing; a name writes that file, its .cfg put back once.
  m.open("saveconfig");
  CHECK(item(m, "saveconfig", "file")->kind == ItemKind::text);
  sm::apply_event({.kind = EventKind::activated, .page = "saveconfig", .item = "save"}, m, host);
  CHECK(m.top().id == "saveconfig");
  m.page("saveconfig")->find("file")->entry = "duel; quit.cfg";
  sm::apply_event({.kind = EventKind::activated, .page = "saveconfig", .item = "save"}, m, host);
  w.con.run();
  CHECK(std::filesystem::exists(dir / "duelquit.cfg"));
  CHECK(m.top().id == "options");
  // In a match neither is offered.
  host.in_level = true;
  sm::refresh(m, host);
  CHECK(item(m, "options", "loadconfig")->disabled && item(m, "options", "saveconfig")->disabled);
  std::filesystem::remove_all(dir);
}

TEST(system_setup_is_four_pages_reached_by_tabs_in_place_of_each_other) {
  World w;
  w.con.cvars().add({.name = "r_mode", .fallback = "3"});
  w.con.cvars().add({.name = "r_picmip", .fallback = "1"});
  w.con.cvars().add({.name = "rate", .fallback = "25000"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "video");
  Menu& m = g.main();
  for (const char* page : {"video", "display", "sound", "network"}) {
    CHECK_MSG(m.page(page) != nullptr && m.page(page)->title == "SYSTEM SETUP", page);
    for (const char* tab : {"tab:video", "tab:display", "tab:sound", "tab:network"})
      CHECK_MSG(item(m, page, tab) != nullptr, std::string(page) + " " + tab);
  }
  // GRAPHICS: the game's sizes by number, the walls' detail (full at the right), the filter.
  const Item* mode = item(m, "video", "r_mode");
  CHECK(mode != nullptr && mode->choices.size() == 12 && mode->choice == 3 &&
        mode->choices[3] == "640x480" && mode->choices[11] == "856x480 wide screen");
  CHECK(item(m, "video", "r_picmip") != nullptr && item(m, "video", "r_texturemode") != nullptr);
  CHECK(item(m, "video", "r_quality") != nullptr);  // the shared picture page's rows after them
  CHECK(item(m, "display", "r_gamma") != nullptr && item(m, "display", "cg_viewsize") != nullptr);
  CHECK(item(m, "network", "rate")->choice == 4);  // LAN/CABLE/XDSL
  CHECK(item(m, "options", "sound") == nullptr);   // SOUND is one of SYSTEM's pages
  // A tab opens its page in place of the one up: BACK leaves the set.
  const size_t depth = m.stack().size();
  sm::apply_event({.kind = EventKind::activated, .page = "video", .item = "tab:network"}, m, host);
  CHECK(m.top().id == "network" && m.stack().size() == depth);
  CHECK(m.top().items[static_cast<size_t>(m.top().focus)].id == "tab:network");
  m.page("network")->find("rate")->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "network", .item = "rate"}, m, host);
  CHECK(w.con.cvars().find("rate")->value == "4000");
  m.page("video")->find("r_mode")->choice = 6;
  sm::apply_event({.kind = EventKind::changed, .page = "video", .item = "r_mode"}, m, host);
  CHECK(w.con.cvars().find("r_mode")->value == "6");
}

// SKIRMISH opens GAME SERVER for a match against bots here: the rows only a server for others
// needs are away, and MULTIPLAYER's way in puts them back where they stood.
TEST(skirmish_hosts_without_the_rows_a_server_for_others_needs) {
  World w;
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  Menu m = sm::build_menu(sm::q3_menu());
  std::vector<std::string> all;
  for (const ge::ui::Item& it : m.page("host")->items) all.push_back(it.id);
  sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "skirmish"}, m, host);
  for (const char* gone : {"maxclients", "sv_lobby", "sv_hostname", "sv_password", "server"})
    CHECK(item(m, "host", gone) == nullptr);
  CHECK(item(m, "host", "map") != nullptr && item(m, "host", "start") != nullptr);
  sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "skirmish"}, m, host);
  sm::apply_event({.kind = EventKind::activated, .page = "multi", .item = "host"}, m, host);
  std::vector<std::string> back;
  for (const ge::ui::Item& it : m.page("host")->items) back.push_back(it.id);
  CHECK(back == all);
}

// GAME SERVER's first step, as the game's: the hosting page's maps four at a time by picture, the
// arrows between the fours, and the game type; each sets the hosting page's own rows.
TEST(the_first_game_server_step_picks_the_map_and_game_type_of_the_hosting_page) {
  World w;
  w.command("map");  // the hosting page's MAP row needs it
  sm::Host host{.console = &w.con,
                .maps = {"q3dm1", "q3dm2", "q3dm3", "q3dm4", "q3dm5", "q3dm6"},
                .table = &sm::q3_menu()};
  Menu m = sm::build_menu(sm::q3_menu());
  sm::refresh(m, host);
  Item* map = m.page("host")->find("map");
  CHECK(map != nullptr && map->choices.size() == 6);
  if (map == nullptr || map->choices.size() != 6) return;
  map->choice = 4;
  sm::apply_event({.kind = EventKind::activated, .page = "multi", .item = "host"}, m, host);
  // The four that hold the map picked: the fifth and sixth, then nothing; no arrow further on.
  CHECK(item(m, "hostmap", "pic1")->text == "q3dm5" && item(m, "hostmap", "pic2")->text == "q3dm6");
  CHECK(item(m, "hostmap", "pic3")->text.empty() && item(m, "hostmap", "pic3")->disabled);
  CHECK(item(m, "hostmap", "next")->disabled && !item(m, "hostmap", "prev")->disabled);
  const auto press = [&](const char* id) {
    sm::apply_event({.kind = EventKind::activated, .page = "hostmap", .item = id}, m, host);
  };
  press("prev");
  CHECK(item(m, "hostmap", "pic1")->text == "q3dm1" && item(m, "hostmap", "prev")->disabled);
  press("pic3");  // a picture picks the hosting page's map
  CHECK(map->choice == 2 && sm::q3_host_maps_shown().picked == 2);
  // The game type picked here is the hosting page's: a flag game dims FRAG LIMIT there.
  Item* type = m.page("hostmap")->find("gametype");
  CHECK(type != nullptr && type->choice == 0);
  if (type == nullptr) return;
  type->choice = 3;
  sm::apply_event({.kind = EventKind::changed, .page = "hostmap", .item = "gametype"}, m, host);
  CHECK(item(m, "host", "g_gametype")->choice == 3);
  CHECK(item(m, "host", "fraglimit")->disabled);
  CHECK(item(m, "hostmap", "gametype")->choice == 3);  // the page shows the hosting page's type
}
