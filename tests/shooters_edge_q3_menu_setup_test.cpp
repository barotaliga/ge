// Quake III Arena's remaining menu pages: cinematics, load and save config, system setup's four
// tabbed pages, skirmish's hosting rows and the first game server step.
//
// ge:summary Tests: Quake III Arena's cinematics, config files, system setup and skirmish pages
// ge:keywords test q3-menu cinematics load-config save-config system-setup skirmish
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

}  // namespace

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
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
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
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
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
  CHECK(item(m, "display", "r_gamma") != nullptr && item(m, "display", "viewsize") != nullptr);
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

// BRIGHTNESS is the game's own r_gamma, a spelling of our gamma with values of its own (one over
// ours): the row is live, reads in the game's values, writes ours and resets with the page.
TEST(brightness_is_the_games_r_gamma_read_and_written_through_our_gamma) {
  World w;
  w.con.cvars().add({.name = "gamma", .fallback = "1", .min = 0.3, .max = 1.5});
  CHECK(w.con.cvars().add_inverse_synonym("r_gamma", "gamma"));
  w.con.cvars().set("gamma", "0.5", ge::console::Source::local);
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "display");
  Menu& m = g.main();
  Item* row = m.page("display")->find("r_gamma");
  CHECK(row != nullptr && !row->disabled);
  CHECK(row != nullptr && row->value == 2);  // our 0.5 is the game's 2, the brightest
  row->value = 1.25;
  sm::apply_event({.kind = EventKind::changed, .page = "display", .item = "r_gamma"}, m, host);
  CHECK(w.con.cvars().find("gamma")->number == 0.8);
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
