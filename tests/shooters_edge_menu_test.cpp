// Shooter's Edge's main menu (games/shooters_edge/menu): the classic pages and their rows; a row
// dimmed while the console knows nothing it needs and lit once it does; a setting read from its
// cvar and written by a console line; NEW GAME's START running the rules on the server and the
// map; ESCAPE opening the menu and going back out of it; the classic pictures read from a pack's
// files and refused without them; the classic layout's rows on the 320 x 200 screen; the modern
// and the classic looks drawing every page clean; LOAD and SAVE's slots, their lines and the
// console lines they run; CLASSIC ENHANCED's LOAD GAME asking the window for a folder and showing
// why one was refused, ENHANCE dimmed until a game is loaded; OPTIONS ▸ SCREENSHOTS looking
// through the screenshots, deleting one after asking, and `menu_screenshots` opening it; DEMOS
// on the root (its own band between the classic strip's), listing the recordings of a folder,
// refusing a file the check refuses and handing one it passes to the window.
//
// ge:summary Tests the main menu: pages, dimming by the console, cvars, START, ESCAPE, both looks
// ge:keywords test menu main-menu dimmed cvar console new-game start escape classic modern layout
// ge:keywords enhance-command load_refused screenshots gallery menu_screenshots
// ge:keywords server-browser demos menu_demos take_demo
// ge:skill ui testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "forward/routes.hpp"
#include "lab/png.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/transport.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/menu/carved_letters.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/plate_letters.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"
#include "ui/raster.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

// A console like the window's: the commands the menu's rows need, the mouse's cvars.
struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  double sensitivity = 0.066;
  bool invert = false;
  std::string hud = "classic";
  World() {
    for (const char* c : {"map", "sv", "quit", "toggleconsole"})
      con.add_command(c, "", [this, c](ge::console::Console&, const ge::console::Args& a) {
        ran.push_back(std::string(c) + (a.size() > 1 ? " " + a.rest(0) : ""));
      });
    con.cvars().bind({.name = "sensitivity", .fallback = "0.066"}, &sensitivity);
    con.cvars().bind({.name = "m_invert", .fallback = "0", .kind = ge::console::CvarKind::boolean},
                     &invert);
    con.cvars().bind(
        {.name = "hud_style", .fallback = "classic", .kind = ge::console::CvarKind::text}, &hud);
  }
};

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p ? p->find(id) : nullptr;
}

std::vector<MenuEvent> press(Menu& m, std::string_view id) {
  CHECK_MSG(m.focus(id), std::string(id) + " is not a stop on page " + m.top().id);
  MenuInput in;
  in.accept = true;
  return m.input(in);
}

sm::FindFile fixture_find(const std::map<std::string, std::vector<uint8_t>, std::less<>>& files) {
  return [&files](std::string_view path, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(path);
    if (it == files.end()) return {};
    return it->second;
  };
}

}  // namespace

TEST(menu_has_the_classic_pages_and_rows) {
  const Menu m = sm::build_menu();
  const Page& root = *m.page("main");
  CHECK(root.items.size() == 6);  // no HELP: its pages show only at the free episode's end
  const char* rows[] = {"games", "single", "multi", "demos", "options", "quit"};
  for (size_t i = 0; i < 6; i++) CHECK(root.items[i].id == rows[i]);
  for (const char* p : {"single", "multi", "host", "setup", "options", "video", "help", "quit"})
    CHECK_MSG(m.page(p) != nullptr, std::string("no page ") + p);
  CHECK(m.page("single")->items.size() == 4);  // three rows, as the classic strip, and BACK
  CHECK(m.page("multi")->items.size() == 5);   // the strip's three, RANKED GAME and BACK
  for (const sm::Entry& e : sm::entries()) {
    // Classic enhance has no page or row of its own: only QUALITY on VIDEO, and only when it
    // is built in. Its other settings are the console's and the config's.
    CHECK_MSG(e.page != "enhanced" && !e.page.starts_with("ce_") && e.opens != "enhanced" &&
                  !e.opens.starts_with("ce_"),
              std::string(e.page) + "." + std::string(e.id));
    const bool built = SE_CLASSIC_ENHANCE || e.needs != "r_quality";
    CHECK_MSG((item(m, e.page, e.id) != nullptr) == built,
              std::string(e.page) + "." + std::string(e.id));
  }
  CHECK(m.page("enhanced") == nullptr);
  CHECK(item(m, "options", "weather") == nullptr);  // no weather over the classic levels
  CHECK((item(m, "video", "r_quality") != nullptr) == SE_CLASSIC_ENHANCE);
}

TEST(play_rows_dim_until_a_game_is_open) {
  World w;
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con, .game_open = false};
  sm::refresh(m, host);
  // Shooter's Edge has no game of its own: SINGLE PLAYER and MULTIPLAYER wait for SELECT GAME.
  CHECK(item(m, "main", "single")->disabled);
  CHECK(item(m, "main", "multi")->disabled);
  CHECK(!item(m, "main", "games")->disabled);
  CHECK(!item(m, "main", "options")->disabled);
  CHECK(!item(m, "main", "quit")->disabled);
  host.game_open = true;
  sm::refresh(m, host);
  CHECK(!item(m, "main", "single")->disabled);
  CHECK(!item(m, "main", "multi")->disabled);
}

TEST(rows_dim_until_the_console_knows_what_they_need) {
  World w;
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}};
  sm::refresh(m, host);
  CHECK(item(m, "single", "new")->disabled);   // no single-player program: no `newgame`
  CHECK(item(m, "single", "load")->disabled);  // no `load` yet
  CHECK(item(m, "multi", "join")->disabled);   // no `connect` yet
  CHECK(item(m, "options", "volume")->disabled);
  CHECK(!item(m, "options", "sensitivity")->disabled);
  CHECK(!item(m, "options", "m_invert")->disabled);
#if SE_CLASSIC_ENHANCE
  CHECK(item(m, "video", "r_quality")->disabled);  // no classic-enhance switches registered
#else
  CHECK(m.page("video")->find("r_quality") == nullptr);  // no classic enhance: no row at all
#endif
  // The day a `load` command lands, LOAD lights up by itself.
  w.con.add_command("load", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::refresh(m, host);
  CHECK(!item(m, "single", "load")->disabled);
  // So does NEW GAME once the packs carry a campaign (the window registers `newgame` then).
  w.con.add_command("newgame", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::refresh(m, host);
  CHECK(!item(m, "single", "new")->disabled);
  // The server's rules light when the server has them; MAX PLAYERS waits for network play.
  ge::console::Cvars server(true);
  server.add({.name = "skill", .fallback = "1"});
  server.add({.name = "fraglimit", .fallback = "20"});
  host.server = &server;
  sm::refresh(m, host);
  CHECK(!item(m, "host", "skill")->disabled);
  CHECK(item(m, "host", "maxclients")->disabled);
  CHECK(!item(m, "host", "fraglimit")->disabled);
  CHECK(item(m, "host", "fraglimit")
            ->choices[static_cast<size_t>(item(m, "host", "fraglimit")->choice)] == "20");
  // HOST NAME is the window's hosting setting (sv_hostname): dimmed until the window hosts, then
  // its name beside it.
  CHECK(item(m, "host", "sv_hostname")->disabled);
  std::string name = "Arena";
  w.con.cvars().bind({.name = "sv_hostname", .fallback = name, .kind = ge::console::CvarKind::text},
                     &name);
  sm::refresh(m, host);
  CHECK_MSG(!item(m, "host", "sv_hostname")->disabled &&
                item(m, "host", "sv_hostname")->text == "HOST NAME  Arena",
            item(m, "host", "sv_hostname")->text);
}

TEST(quakes_episodes_follow_the_maps_the_packs_hold) {
  std::vector<std::string> shareware = {"start"};
  for (int i = 1; i <= 8; i++) shareware.push_back("e1m" + std::to_string(i));
  std::vector<sm::Episode> eps = sm::episodes_for(shareware);
  CHECK(eps.size() == 2 && eps[0].name == "Welcome to Quake" && eps[1].name == "Doomed Dimension");
  CHECK(eps[1].levels.size() == 8 && eps[1].levels[0].name == "Slipgate Complex");
  std::vector<std::string> full = shareware;
  for (const char* m : {"e2m1", "e3m1", "e4m1", "end", "dm1"}) full.emplace_back(m);
  eps = sm::episodes_for(full);
  CHECK(eps.size() == 7 && eps[6].name == "Deathmatch Arena" && eps[6].levels.size() == 6);
  int e = -1, l = -1;
  CHECK(sm::level_of(eps, "e3m4", &e, &l) && e == 3 && l == 3);
  CHECK(eps[3].levels[3].name == "Satan's Dark Delight");
  CHECK(!sm::level_of(eps, "aerowalk", &e, &l));
  eps = sm::episodes_for(std::vector<std::string>{"start", "hip1m1", "hip2m1", "hipdm1"});
  CHECK(eps.size() == 4 && eps[0].name == "Scourge of Armagon" &&
        eps[0].levels[0].name == "Command HQ");
  eps = sm::episodes_for(std::vector<std::string>{"start", "r1m1", "ctf1"});
  CHECK(eps.size() == 3 && eps[2].levels[0].map == "ctf1");
  CHECK(sm::episodes_for(std::vector<std::string>{"q2dm1"}).empty());
}

TEST(the_host_page_keeps_episode_level_and_map_together) {
  World w;
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1", "e1m2", "e2m1", "aerowalk"}};
  sm::refresh(m, host);
  CHECK(!item(m, "host", "episode")->disabled);
  CHECK(item(m, "host", "episode")->choices.size() == 3);  // its first three episodes
  m.open("host");
  CHECK(m.focus("episode"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  const Item* map = item(m, "host", "map");
  CHECK(map->choices[static_cast<size_t>(map->choice)] == "e1m1");
  CHECK(item(m, "host", "level")->choices[0] == "Slipgate Complex");
  CHECK(m.focus("level"));
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(map->choices[static_cast<size_t>(map->choice)] == "e1m2");
  // A map picked that a list holds sets its episode and level; another keeps them.
  CHECK(m.focus("map"));
  MenuInput left;
  left.left = true;
  for (const MenuEvent& e : m.input(left)) sm::apply_event(e, m, host);
  CHECK(map->choices[static_cast<size_t>(map->choice)] == "e1m1");
  CHECK(item(m, "host", "level")->choice == 0);
}

TEST(quakes_quit_box_holds_eight_jokes_of_four_lines_of_24) {
  for (size_t i = 0; i < sm::kQuitJokes; i++)
    for (const std::string_view line : sm::quit_joke(i)) CHECK(line.size() == 24);
  CHECK(sm::quit_joke(4)[0] == " Press Y to quit like a ");
}

TEST(a_setting_is_its_cvar_read_and_written) {
  World w;
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con};
  w.con.execute("m_invert 1");
  sm::refresh(m, host);
  CHECK(item(m, "options", "m_invert")->on);
  m.open("options");
  for (const MenuEvent& e : press(m, "m_invert")) sm::apply_event(e, m, host);
  CHECK(!w.invert);
  CHECK(m.focus("sensitivity"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(w.sensitivity > 0.066);
  sm::reset_defaults(host);
  CHECK(w.sensitivity == 0.066);
}

TEST(new_game_start_runs_the_rules_then_the_map) {
  World w;
  Menu m = sm::build_menu();
  ge::console::Cvars server(true);
  for (const char* c : {"deathmatch", "fraglimit", "timelimit", "teamplay"})
    server.add({.name = c, .fallback = "0"});
  sm::Host host{.console = &w.con, .server = &server, .maps = {"start", "dm1", "arena"}};
  sm::refresh(m, host);
  m.open("multi");
  for (const MenuEvent& e : press(m, "host")) sm::apply_event(e, m, host);
  CHECK(m.top().id == "host");
  CHECK(m.focus("map"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  sm::Outcome out = sm::Outcome::none;
  for (const MenuEvent& e : press(m, "start")) out = sm::apply_event(e, m, host);
  CHECK(out == sm::Outcome::close);
  CHECK(std::find(w.ran.begin(), w.ran.end(), "sv fraglimit 0") != w.ran.end());
  CHECK(std::find(w.ran.begin(), w.ran.end(), "sv teamplay 0") != w.ran.end());
  CHECK(!w.ran.empty() && w.ran.back() == "map dm1");
}

TEST(dissolution_offers_its_team_games_on_the_teamplay_row) {
  World w;
  Menu m = sm::build_menu();
  ge::console::Cvars server(true);
  for (const char* c : {"deathmatch", "fraglimit", "timelimit", "teamplay"})
    server.add({.name = c, .fallback = "0"});
  // The base game's packs: off, no friendly fire, friendly fire.
  sm::Host base{.console = &w.con, .server = &server, .maps = {"start", "dm1"}};
  sm::refresh(m, base);
  CHECK(item(m, "host", "teamplay")->choices.size() == 3);
  // Dissolution of Eternity's: its tag and flag games too, left of off wrapping to the last.
  sm::Host rogue{.console = &w.con, .server = &server, .maps = {"start", "r1m1", "ctf1"}};
  sm::refresh(m, rogue);
  const std::vector<std::string> want = {"OFF",           "NO FRIENDLY FIRE", "FRIENDLY FIRE",
                                         "TAG",           "CAPTURE THE FLAG", "ONE FLAG CTF",
                                         "THREE TEAM CTF"};
  CHECK(item(m, "host", "teamplay")->choices == want);
  m.open("multi");
  for (const MenuEvent& e : press(m, "host")) sm::apply_event(e, m, rogue);
  CHECK(m.focus("teamplay"));
  MenuInput left;
  left.left = true;
  for (const MenuEvent& e : m.input(left)) sm::apply_event(e, m, rogue);
  for (const MenuEvent& e : press(m, "start")) sm::apply_event(e, m, rogue);
  CHECK_MSG(std::find(w.ran.begin(), w.ran.end(), "sv teamplay 6") != w.ran.end(),
            w.ran.empty() ? std::string() : w.ran.front());
  // Set to capture the flag, the row shows it; the base game's packs show it as off.
  server.set("teamplay", "4", ge::console::Source::local);
  sm::refresh(m, rogue);
  CHECK(item(m, "host", "teamplay")->choice == 4);
  sm::refresh(m, base);
  CHECK(item(m, "host", "teamplay")->choice == 0 && sm::teamplay_choices(rogue.maps) == 7);
}

TEST(ranked_game_looks_for_a_duel_once_the_console_can) {
  World w;
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con};
  sm::refresh(m, host);
  CHECK(item(m, "multi", "ranked")->disabled);  // no `ranked` command: no account client
  w.con.add_command("ranked", "", [&w](ge::console::Console&, const ge::console::Args& a) {
    w.ran.push_back("ranked " + a.rest(0));
  });
  sm::refresh(m, host);
  CHECK(!item(m, "multi", "ranked")->disabled);
  m.open("multi");
  for (const MenuEvent& e : press(m, "ranked")) sm::apply_event(e, m, host);
  CHECK(m.top().id == "ranked");
  sm::Outcome out = sm::Outcome::none;
  for (const MenuEvent& e : press(m, "duel")) out = sm::apply_event(e, m, host);
  CHECK(out == sm::Outcome::close);
  CHECK(!w.ran.empty() && w.ran.back() == "ranked 1on1");
  m.open("ranked");
  for (const MenuEvent& e : press(m, "leave")) sm::apply_event(e, m, host);
  CHECK(w.ran.back() == "ranked leave");
}

// GAME TYPE COOPERATIVE with a campaign to play starts a coop game on the map, so bots may join;
// DEATHMATCH starts the map as a match.
TEST(new_game_asks_first_while_a_game_runs) {
  World w;
  w.con.add_command("newgame", "", [&w](ge::console::Console&, const ge::console::Args&) {
    w.ran.push_back("newgame");
  });
  Menu m = sm::build_menu();
  sm::Host idle{.console = &w.con};
  sm::refresh(m, idle);
  m.open("single");
  for (const MenuEvent& e : press(m, "new")) sm::apply_event(e, m, idle);
  CHECK(w.ran.size() == 1);  // no game running: started at once
  // A game running: the question, then its YES starts the new game.
  w.ran.clear();
  ge::console::Cvars server(true);
  sm::Host host{.console = &w.con, .server = &server};
  m.reset();
  sm::refresh(m, host);
  m.open("single");
  for (const MenuEvent& e : press(m, "new")) sm::apply_event(e, m, host);
  CHECK(w.ran.empty());
  CHECK(m.top().id == "newgame");
  for (const MenuEvent& e : press(m, "yes")) sm::apply_event(e, m, host);
  CHECK(w.ran.size() == 1 && w.ran.back() == "newgame");
}

TEST(new_game_start_cooperative_starts_a_coop_game) {
  World w;
  w.con.add_command("coopgame", "", [&w](ge::console::Console&, const ge::console::Args& a) {
    w.ran.push_back("coopgame " + a.rest(0));
  });
  Menu m = sm::build_menu();
  ge::console::Cvars server(true);
  for (const char* c : {"deathmatch", "fraglimit", "timelimit", "teamplay"})
    server.add({.name = c, .fallback = "0"});
  sm::Host host{.console = &w.con, .server = &server, .maps = {"start", "e1m1"}};
  sm::refresh(m, host);
  m.open("multi");
  for (const MenuEvent& e : press(m, "host")) sm::apply_event(e, m, host);
  CHECK(m.focus("map"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  for (const MenuEvent& e : press(m, "start")) sm::apply_event(e, m, host);
  CHECK(std::find(w.ran.begin(), w.ran.end(), "sv deathmatch 0") != w.ran.end());
  CHECK_MSG(!w.ran.empty() && w.ran.back() == "coopgame 0 e1m1", w.ran.back());
  // DEATHMATCH: the map as a match.
  w.ran.clear();
  m.open("multi");
  for (const MenuEvent& e : press(m, "host")) sm::apply_event(e, m, host);
  CHECK(m.focus("deathmatch"));
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  for (const MenuEvent& e : press(m, "start")) sm::apply_event(e, m, host);
  CHECK(std::find(w.ran.begin(), w.ran.end(), "sv deathmatch 1") != w.ran.end());
  CHECK_MSG(!w.ran.empty() && w.ran.back().rfind("map ", 0) == 0, w.ran.back());
}

TEST(escape_opens_the_menu_and_backs_out_of_it) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start"}};
  g.update({}, true, host, 0.016);
  CHECK(g.open());
  CHECK(!g.classic());  // no pictures: the modern look
#if SE_CLASSIC_ENHANCE
  CHECK(!item(g.main(), "video", "r_quality")->disabled);  // the classic-enhance switches are there
#endif
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);  // SELECT GAME, the root's first row
  CHECK(g.in_games());
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);
  CHECK(!g.in_games() && g.open() && g.main().top().id == "main");
  MenuInput down;
  down.down = true;
  g.update(down, false, host, 0.016);
  g.update(accept, false, host, 0.016);  // SINGLE PLAYER
  CHECK(g.main().top().id == "single");
  g.update(back, false, host, 0.016);
  CHECK(g.main().top().id == "main");
  g.update(back, false, host, 0.016);
  CHECK(!g.open());
  w.con.execute("menu_quit");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.main().top().id == "quit");
  g.update(accept, false, host, 0.016);  // YES
  CHECK(!w.ran.empty() && w.ran.back() == "quit");
}

TEST(quakes_menu_words_open_each_page) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start"}};
  const struct {
    const char* word;
    const char* page;
  } words[] = {{"menu_singleplayer", "single"}, {"menu_load", "load"},   {"menu_save", "save"},
               {"menu_multiplayer", "multi"},   {"menu_setup", "setup"}, {"menu_keys", "controls"},
               {"menu_video", "video"}};
  for (const auto& wp : words) {
    w.con.execute(wp.word);
    g.update({}, false, host, 0.016);
    CHECK_MSG(g.open() && g.main().top().id == wp.page, wp.word);
  }
}

TEST(every_press_leaves_the_sound_it_makes) {
  using ge::ui::MenuCue;
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start"}};
  g.update({}, false, host, 0.016);
  CHECK(g.take_cue() == MenuCue::none);  // closed, nothing pressed: silent
  g.update({}, true, host, 0.016);       // Escape opens it
  CHECK(g.take_cue() == MenuCue::enter);
  CHECK(g.take_cue() == MenuCue::none);  // taken once
  MenuInput down;
  down.down = true;
  g.update(down, false, host, 0.016);  // the cursor moves
  CHECK(g.take_cue() == MenuCue::move);
  MenuInput up;
  up.up = true;
  g.update(up, false, host, 0.016);
  CHECK(g.take_cue() == MenuCue::move);
  g.update(down, false, host, 0.016);  // past SELECT GAME, the first row
  CHECK(g.take_cue() == MenuCue::move);
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);  // into SINGLE PLAYER
  CHECK(g.main().top().id == "single");
  CHECK(g.take_cue() == MenuCue::enter);
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);  // out to the main menu
  CHECK(g.main().top().id == "main");
  CHECK(g.take_cue() == MenuCue::back);
  g.update(back, false, host, 0.016);  // the menu closed
  CHECK(!g.open());
  CHECK(g.take_cue() == MenuCue::back);
  w.con.execute("togglemenu");  // the console's Escape opens it, and closes it again
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.take_cue() == MenuCue::enter);
  w.con.execute("togglemenu");
  g.update({}, false, host, 0.016);
  CHECK(!g.open() && g.take_cue() == MenuCue::back);
}

TEST(customize_controls_shows_the_binds_and_binds_the_next_key) {
  World w;
  w.con.add_button("forward", "");
  w.con.add_button("jump", "");
  w.con.execute("bind w +forward; bind up +forward; bind space +jump");
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con};
  CHECK(sm::bound_keys(w.con.binds(), "+forward") == (std::vector<std::string>{"up", "w"}));
  CHECK(sm::keys_text(sm::bound_keys(w.con.binds(), "+forward")) == "UP, W");
  CHECK(sm::keys_text({}) == "---");
  g.show(host, "controls");
  CHECK(item(g.main(), "controls", "c1")->choices[0] == "UP, W");  // MOVE FORWARD
  CHECK(item(g.main(), "controls", "c0")->disabled);               // no +attack button here
  CHECK(g.main().focus("c5"));                                     // JUMP
  // The look keys close the page: look up and down, center view, mouse and keyboard look.
  CHECK(item(g.main(), "controls", "c20")->text == "LOOK UP");
  CHECK(item(g.main(), "controls", "c22")->text == "CENTER VIEW");
  CHECK(item(g.main(), "controls", "c24")->text == "KEYBOARD LOOK");
  // The weapon steps are two rows, and a key bound by Quake's impulse is the row's key too.
  CHECK(item(g.main(), "controls", "c10")->text == "NEXT WEAPON");
  CHECK(item(g.main(), "controls", "c11")->text == "PREV WEAPON");
  w.con.execute("bind pgdn \"impulse 10\"; bind ] weapnext; bind [ \"impulse 12\"");
  CHECK(sm::bound_keys(w.con.binds(), "weapnext") == (std::vector<std::string>{"]", "pgdn"}));
  CHECK(sm::bound_keys(w.con.binds(), "weapprev") == std::vector<std::string>{"["});
  sm::unbind_control(w.con, "weapnext");
  CHECK(sm::bound_keys(w.con.binds(), "weapnext").empty());
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.waiting_key());
  CHECK(item(g.main(), "controls", "c5")->choices[0] == "PRESS A KEY");
  g.press_key("enter", host);  // the frame's own ENTER binds nothing
  CHECK(g.waiting_key());
  g.update({}, false, host, 0.016);
  g.press_key("mouse2", host);
  CHECK(!g.waiting_key());
  CHECK(w.con.binds().get(ge::console::BindMode::game, "mouse2") == "+jump");
  CHECK(item(g.main(), "controls", "c5")->choices[0] == "MOUSE2");  // "MOUSE2, SPACE" is too wide
  // A third key replaces both; BACKSPACE clears; ESCAPE leaves the move as it was.
  CHECK(sm::bind_control(w.con, "+jump", "e"));
  CHECK(sm::bound_keys(w.con.binds(), "+jump") == std::vector<std::string>{"e"});
  CHECK(!sm::bind_control(w.con, "+jump", "nosuchkey"));
  g.update(accept, false, host, 0.016);
  g.update({}, false, host, 0.016);
  g.press_key("escape", host);
  CHECK(sm::bound_keys(w.con.binds(), "+jump") == std::vector<std::string>{"e"});
  g.update(accept, false, host, 0.016);
  g.update({}, false, host, 0.016);
  g.press_key("backspace", host);
  CHECK(sm::bound_keys(w.con.binds(), "+jump").empty());
  CHECK(item(g.main(), "controls", "c5")->choices[0] == "---");
}

TEST(brightness_is_gamma_drawn_brighter_to_the_right) {
  World w;
  double gamma = 1;
  w.con.cvars().bind({.name = "gamma", .fallback = "1", .min = 0.3, .max = 1.5}, &gamma);
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con};
  sm::refresh(m, host);
  CHECK(item(m, "options", "gamma")->value == 0);  // gamma 1: the slider's left end, 0 %
  m.open("options");
  CHECK(m.focus("gamma"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(std::fabs(gamma - 0.95) < 1e-9);  // a step right (10 %) is brighter: a lower gamma
  w.con.execute("gamma 0.5");
  sm::refresh(m, host);
  CHECK(item(m, "options", "gamma")->value == 100);
}

#if SE_CLASSIC_ENHANCE  // its settings exist only when classic enhance is built in
TEST(classic_enhance_is_the_consoles_not_the_menus) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  // Its switches and `enhance` are on the console; no page of the menu shows them.
  for (const char* name : {"r_water", "r_rebake", "fs_enhance_auto"})
    CHECK_MSG(w.con.cvars().find(name) != nullptr, name);
  CHECK(w.con.has_command("r_quality"));
  CHECK(w.con.cvars().find("fs_enhance_auto")->value == "1");  // a game loaded is enhanced at once
  CHECK(w.con.has_command("enhance"));
  // With no game loaded, `enhance` says why it did nothing.
  std::string why;
  CHECK(!g.enhance_game(&why));
  CHECK(why.find("SELECT GAME") != std::string::npos);
  w.con.execute("enhance");
  CHECK(g.job() == nullptr);
}
#endif

TEST(select_game_opens_a_kept_install_and_asks_for_a_folder_otherwise) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con};
  int listed = 0;
  g.games().set_lister([&listed] {
    listed++;
    return std::vector<sm::GameRow>{
        {.id = "q1", .install = "/a/game", .playing = true},
        {.id = "q2", .install = "/b/game", .playing = false},
    };
  });
  w.con.execute("menu_games");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.in_games() && listed == 1);
  // The names are pictures, never words: each game's decodes, an unknown id's is empty.
  CHECK(!sm::game_name_picture("q1").rgba.empty());
  CHECK(!sm::game_name_picture("q2").rgba.empty());
  CHECK(sm::game_name_picture("other").rgba.empty());
  // The cursor starts on the game playing; ENTER on it goes back to the root.
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(!g.in_games() && g.main().top().id == "main");
  CHECK(!g.take_game().asked);
  // The other game with a kept install: the window is asked to open it.
  g.show(host, "games");
  MenuInput down;
  down.down = true;
  g.update(down, false, host, 0.016);
  g.update(accept, false, host, 0.016);
  sm::GameMenu::GameAsk ask = g.take_game();
  CHECK(ask.asked && !ask.browse && ask.id == "q2" && ask.install == "/b/game");
  CHECK(!g.take_game().asked);  // once
  // ADD GAME, the last row: the folder chooser.
  g.update(down, false, host, 0.016);
  g.update(accept, false, host, 0.016);
  ask = g.take_game();
  CHECK(ask.asked && ask.browse && ask.id.empty());
}

TEST(classic_pictures_are_read_from_the_packs_files) {
  const auto files = sm::fixture_files();
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_classic_art(fixture_find(files), &art, &error), error);
  CHECK(art.loaded());
  CHECK(art.glyphs.width == 128 && art.glyphs.height == 128);
  for (std::string_view n : sm::classic_picture_names())
    CHECK_MSG(art.find(n) != nullptr, std::string(n));
  CHECK(sm::help_pages(art) == 6);
  // Without the main strip the pack offers no classic look.
  auto lacking = files;
  lacking.erase("gfx/mainmenu.lmp");
  CHECK(!sm::load_classic_art(fixture_find(lacking), &art, &error));
  CHECK(error.find("mainmenu") != std::string::npos);
}

// LOAD, SAVE and CUSTOMIZE CONTROLS are titled in the pack's own pictures, as the other pages.
TEST(classic_load_save_and_controls_pages_wear_their_title_pictures) {
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_classic_art(fixture_find(sm::fixture_files()), &art, &error), error);
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start"}};
  g.set_art(std::move(art));
  for (const auto& [page, title] : {std::pair{"load", "p_load"}, std::pair{"save", "p_save"},
                                    std::pair{"controls", "ttl_cstm"}}) {
    g.show(host, page);
    DrawList dl;
    dl.begin(1280, 720);
    g.draw(dl, 1280, 720, 0);
    int n = 0;
    for (const auto& c : dl.cmds()) n += c.box.image == g.art().find(title) ? 1 : 0;
    CHECK_MSG(n == 1, page);
  }
}

TEST(a_classic_game_s_console_is_in_its_letters_over_its_background) {
  const auto files = sm::fixture_files();
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_classic_art(fixture_find(files), &art, &error), error);
  sm::ClassicConsole look;
  sm::classic_console(art, look);
  CHECK(look.on() && look.style.font == &look.font);
  CHECK(look.back != nullptr && look.back == art.find("conback"));
  ge::console::Console con;
  ge::console::ConsoleView view(con);
  view.add(ge::console::LineKind::output, "a line");
  view.set_open(true);
  for (int k = 0; k < 60; k++) view.frame(1 / 30.0);
  DrawList dl;
  dl.begin(1280, 720);
  sm::draw_game_console(dl, view, look, 0);
  int backs = 0;
  for (const auto& c : dl.cmds()) backs += c.box.image == look.back ? 1 : 0;
  CHECK(backs == 1);
  // con_background: another picture, read once and drawn in its place; one that does not read
  // leaves the game's own.
  int reads = 0;
  look.read_back = [&reads](std::string_view name, ge::ui::Image* out) {
    ++reads;
    if (name != "inter") return false;
    out->width = out->height = 2;
    out->rgba.assign(16, 255);
    return true;
  };
  look.back_name = "inter";
  const ge::ui::Image* other = look.background();
  CHECK(other != nullptr && other != look.back && other->width == 2);
  CHECK(look.background() == other && reads == 1);
  look.back_name = "missing";
  CHECK(look.background() == look.back && reads == 2);
  look.back_name = "conback";
  CHECK(look.background() == look.back && reads == 2);
  // No pictures read: the engine's own look, no background.
  sm::ClassicConsole none;
  sm::classic_console(sm::ClassicArt{}, none);
  CHECK(!none.on() && none.back == nullptr);
}

TEST(load_and_save_show_the_slots_and_run_their_lines) {
  World w;
  for (const char* c : {"load", "save"})
    w.con.add_command(c, "", [&w, c](ge::console::Console&, const ge::console::Args& a) {
      w.ran.push_back(std::string(c) + " " + a.rest(0));
    });
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con};
  host.saves.assign(sm::kSaveSlots, {});
  host.saves[3] = "the hall, kills 3/12";
  host.saves[5] = "the long corridor of doors, kills 4/31";
  host.saves[6] = "the gate house of the far keep kills:0/12";
  sm::refresh(m, host);
  CHECK(item(m, "load", "s5")->text == "the long corrido, kills 4/31");  // the modern look
  sm::refresh(m, host, true);  // Quake's classic page: the whole comment line, 39 characters
  CHECK(item(m, "load", "s5")->text == "the long corridor of doors, kills 4/31");
  CHECK(item(m, "load", "s6")->text == "the gate house of the far ke kills:0/12");
  sm::refresh(m, host);
  CHECK(item(m, "single", "load")->opens == "load");
  CHECK(item(m, "single", "save")->opens == "save");
  CHECK(m.page("load")->items.size() == sm::kSaveSlots + 1);  // the slots and BACK
  CHECK(item(m, "load", "s0")->disabled);                     // an empty slot loads nothing
  CHECK(item(m, "load", "s0")->text == sm::kUnusedSlot);
  CHECK(!item(m, "load", "s3")->disabled);
  CHECK(item(m, "load", "s3")->text == "the hall, kills 3/12");
  CHECK(!item(m, "save", "s0")->disabled);  // any slot takes a save
  // A slot pressed runs its line and closes the menu.
  m.open("load");
  for (const MenuEvent& e : press(m, "s3"))
    CHECK(sm::apply_event(e, m, host) ==
          (e.kind == EventKind::activated ? sm::Outcome::close : sm::Outcome::none));
  m.reset();
  m.open("save");
  for (const MenuEvent& e : press(m, "s0")) sm::apply_event(e, m, host);
  CHECK(w.ran.size() == 2 && w.ran[0] == "load s3" && w.ran[1] == "save s0");
  // Without the commands both pages are dimmed.
  World bare;
  sm::Host none{.console = &bare.con};
  none.saves = host.saves;
  sm::refresh(m, none);
  CHECK(item(m, "load", "s3")->disabled && item(m, "save", "s0")->disabled);
}

TEST(setup_shows_the_hostname_beside_its_row) {
  World w;
  w.con.cvars().add({"sv_hostname", "Shooter's Edge", 0, "", ge::console::CvarKind::text});
  w.con.cvars().set("sv_hostname", "Den", ge::console::Source::local);
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con};
  g.show(host, "setup");
  const auto* row = item(g.main(), "setup", "hostname");
  CHECK(row != nullptr && row->text == "HOSTNAME  Den");
  CHECK(g.main().page("setup")->items[0].id == "hostname");  // the first row, as Quake's
}

TEST(a_classic_page_longer_than_the_screen_scrolls_to_its_focus) {
  const auto files = sm::fixture_files();
  World w;
  for (const char* b : {"forward", "lookup", "klook"}) w.con.add_button(b, "");
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con};
  sm::ClassicArt art;
  std::string error;
  CHECK(sm::load_classic_art(fixture_find(files), &art, &error));
  g.set_art(art);
  g.show(host, "controls");
  for (const char* row : {"c1", "c24", "c20", "c1"}) {
    CHECK(g.main().focus(row));
    DrawList dl;
    dl.begin(640, 400);
    g.draw(dl, 640, 400, 0.25);
    CHECK_MSG(g.problems().empty(), row);
  }
}

TEST(both_looks_lay_every_page_out_clean) {
  const auto files = sm::fixture_files();
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}};
  host.saves = {"", "the hall, kills 3/12", "a line longer than the label column holds"};
  sm::ClassicArt art;
  std::string error;
  CHECK(sm::load_classic_art(fixture_find(files), &art, &error));
  for (const char* look : {"modern", "classic"}) {
    if (std::string(look) == "classic") g.set_art(art);
    for (const char* page :
         {"main", "single", "multi", "host", "setup", "options", "video", "weapon", "controls",
          "help", "quit", "load", "save", "games", "ranked"}) {
      for (const auto& [width, height] : {std::pair{1280, 720}, std::pair{390, 844}}) {
        g.show(host, page);
        CHECK(g.classic() == (std::string(look) == "classic"));
        DrawList dl;
        dl.begin(width, height);
        g.draw(dl, width, height, 0.25);
        for (const std::string& p : g.problems())
          CHECK_MSG(false, std::string(look) + " " + page + ": " + p);
        CHECK(dl.size() > 0);
      }
    }
  }
  // The classic root's rows are the strip's, 20 classic px apart, the cursor's row lit.
  g.show(host, "main");
  const sm::ClassicLayout l = sm::layout_classic(g.main(), art, 1280, 720);
  CHECK(l.strip && l.scale == 3);
  CHECK(l.items[1].y - l.items[0].y == 60);
  // SELECT GAME and DEMOS have no words in the strip: each its own band, the strip's rows in
  // between and after.
  CHECK(l.bands[0] == -1 && l.bands[1] == 0 && l.bands[2] == 1 && l.bands[3] == -1 &&
        l.bands[4] == 2);
  CHECK(l.items[4].y - l.items[3].y == 60);

  // DEMOS and SELECT GAME set in the strips' own letters, each cut into its own picture, only on
  // the strips the cuts were measured on: the stand-in's strips have another print, so no letter
  // is cut and the rows fall back to the glyphs; with the pack's print, a picture a letter.
  CHECK(art.strip_print != 0 && art.letters.empty());
  const auto letters = [](const sm::ClassicArt& a, const DrawList& dl) {
    int n = 0;
    // The carved letters at every tone (SELECT GAME greys the games not playing).
    for (const auto& c : dl.cmds())
      for (const sm::Tone tone : {sm::Tone::full, sm::Tone::half, sm::Tone::grey})
        for (const auto& [ch, img] : sm::toned(a.letters, tone)) n += c.box.image == &img ? 1 : 0;
    return n;
  };
  const auto root = [&](const sm::ClassicArt& a, const ge::ui::Image* img) {
    DrawList dl;
    dl.begin(1280, 720);
    sm::draw_classic(dl, g.main(), a, l, 0, 0);
    int n = 0;
    for (const auto& c : dl.cmds()) n += c.box.image == img ? 1 : 0;
    return std::pair{n, letters(a, dl)};
  };
  // The pack's strips stood in by solid ones of their size, so every letter's box is cut whole.
  sm::ClassicArt pack = art;
  pack.pictures["mainmenu"] = make_image(240, 112, hex(0x804020));
  pack.pictures["sp_menu"] = make_image(232, 64, hex(0x804020));
  pack.strip_print = 0xb378b8eec94a7f36ULL;
  sm::cut_letters(&pack);
  CHECK(pack.letters.size() == 52);  // A to Z and a to z: 15 cut, the rest carved
  // Every letter its own columns, on the 24 px line (the tails below the 20 px row).
  for (const auto& [ch, img] : pack.letters) CHECK(img.height == 24 && img.width > 0);
  CHECK(root(art, nullptr).second == 0);
  CHECK(root(pack, nullptr).second == 5 + 10);  // DEMOS, SELECT GAME (the space no picture)
  CHECK(root(pack, &pack.glyphs).first < root(art, &art.glyphs).first);
  CHECK(sm::carved_text_width(pack, "Demos") > 0 && sm::carved_text_width(pack, "Demos!") == 0);

  // SELECT GAME's title and the games' names: a picture a letter, five for Quake and
  // seven for Quake II's (its numeral); the stand-in's draw none and fall back to the pictures.
  const auto names = [&](const sm::ClassicArt& a) {
    sm::GamesPage page;
    page.set_games({{.id = "q1", .install = "/a"}, {.id = "q2", .install = "/b"}});
    DrawList dl;
    dl.begin(1280, 720);
    page.draw_classic(dl, a, 1280, 720, 0);
    return letters(a, dl);
  };
  CHECK(names(art) == 0);
  CHECK(names(pack) == 10 + 5 + 7);

  // A speck a letter's box catches of a neighbour is left out: the u here a 5 px square and a
  // 2 px speck beside it in Quit's u box.
  sm::ClassicArt specks = pack;
  Image strip = make_image(240, 100, hex(0x000000, 0));
  const auto dot = [&](int x, int y) {
    const size_t i = (static_cast<size_t>(y) * 240 + static_cast<size_t>(x)) * 4;
    strip.rgba[i] = 200;
    strip.rgba[i + 3] = 255;
  };
  for (int y = 85; y < 90; y++)
    for (int x = 25; x < 30; x++) dot(x, y);
  dot(38, 92);
  dot(39, 92);
  specks.pictures["mainmenu"] = strip;
  sm::cut_letters(&specks);
  CHECK(specks.letters.count('u') == 1 && specks.letters.at('u').width == 5);
  CHECK(specks.letters.count('i') == 0);  // Quit's i box holds nothing here
}

TEST(q2_s_menu_is_drawn_in_its_plates_and_banners) {
  // Quake II's pictures at their sizes, painted flat: the plates, their lit copies, the plaque,
  // the logo, the cursor's frames and the banners.
  sm::ClassicArt art;
  art.glyphs = make_image(128, 128, hex(0xffffff));
  const std::pair<const char*, int> plates[] = {{"m_main_game", 99},
                                                {"m_main_multiplayer", 215},
                                                {"m_main_options", 150},
                                                {"m_main_quit", 100},
                                                {"m_main_video", 118}};
  for (const auto& [name, w] : plates) {
    art.pictures.emplace(name, make_image(w, 32, hex(0x2c2c2c)));
    art.pictures.emplace(std::string(name) + "_sel", make_image(w, 32, hex(0x303030)));
  }
  // One letter's ink on MULTIPLAYER's tag: a bright bar in its I's cell (x 86 to 102), plain and
  // lit, reaching the pad of its T's cell (to x 89).
  for (const auto& [name, v] :
       {std::pair{"m_main_multiplayer", 0xc0}, {"m_main_multiplayer_sel", 0xe0}})
    for (int y = 8; y <= 21; y++)
      for (int x = 89; x <= 95; x++)
        for (int c = 0; c < 3; c++)
          art.pictures.at(name).rgba[(static_cast<size_t>(y) * 215 + static_cast<size_t>(x)) * 4 +
                                     static_cast<size_t>(c)] = static_cast<uint8_t>(v);
  art.pictures.emplace("m_main_plaque", make_image(38, 166, hex(0x303030)));
  art.pictures.emplace("m_main_logo", make_image(36, 42, hex(0x303030)));
  for (int f = 0; f < 15; f++)
    art.pictures.emplace("m_cursor" + std::to_string(f), make_image(22, 29, hex(0xff0000)));
  for (const char* b : {"m_banner_game", "m_banner_multiplayer", "m_banner_options",
                        "m_banner_video", "m_banner_join_server"})
    art.pictures.emplace(b, make_image(275, 32, hex(0x505050)));
  CHECK(art.plates() && !art.loaded() && art.menu_ready());
  CHECK(art.screen_height() == 240);
  CHECK(sm::banner_of("options") == "m_banner_options" && sm::banner_of("help").empty());

  // Every page reads on the 320 x 240 screen; the root a plate a row, 36 classic px apart.
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}};
  g.set_art(art);
  CHECK(g.classic());
  for (const char* page :
       {"main", "single", "multi", "options", "video", "help", "quit", "games"}) {
    g.show(host, page);
    DrawList dl;
    dl.begin(1280, 720);
    g.draw(dl, 1280, 720, 0.25);
    for (const std::string& p : g.problems()) CHECK_MSG(false, std::string(page) + ": " + p);
  }
  g.show(host, "main");
  const sm::ClassicLayout l = sm::layout_classic(g.main(), art, 1280, 720);
  CHECK(l.plates && !l.strip && l.scale == 3);
  CHECK(l.items[1].y - l.items[0].y == 108);
  CHECK(l.items[1].w == 99 * 3);  // SINGLE PLAYER is Quake II's GAME plate
  for (const Rect& r : l.items) CHECK(r.w <= 0 || (r.y >= 0 && r.bottom() <= 720));

  // SELECT GAME and DEMOS built from the plates only where they were measured: elsewhere in
  // big glyphs.
  const auto glyphs = [&](const sm::ClassicArt& a) {
    DrawList dl;
    dl.begin(1280, 720);
    sm::draw_classic(dl, g.main(), a, sm::layout_classic(g.main(), a, 1280, 720), 0, 0);
    int n = 0;
    for (const auto& c : dl.cmds()) n += c.box.image == &a.glyphs ? 1 : 0;
    return n;
  };
  sm::ClassicArt pack = art;
  pack.strip_print = sm::kPlatePrint;
  sm::cut_plate_letters(&art);  // not the measured plates: nothing cut
  CHECK(art.letters.empty() && art.letters_lit.empty());
  sm::cut_plate_letters(&pack);
  // A to Z and a to z, both ends and the metal, plain and lit; every letter the tag's height with
  // a 4 px pad each side of its cell, a small letter three px narrower than its capital, a lit
  // letter as wide as its plain one.
  CHECK(pack.letters.size() == 55 && pack.letters_lit.size() == 55);
  for (const auto& [c, img] : pack.letters) {
    CHECK(img.height == 32 && img.width > 0);
    CHECK(pack.letters_lit.at(c).width == img.width);
    if (c >= 'a' && c <= 'z')
      CHECK(img.width + 3 == pack.letters.at(static_cast<char>(c - 32)).width);
  }
  CHECK(pack.letters.at('I').width == 17 + 8 && pack.letters.at('_').width == 120);
  // The I is its bar and a rim of the tag around it, see-through beyond; the T beside it holds
  // none of the I's ink, though the bar reaches its pad.
  const auto px = [](const Image& img, int x, int y) {
    const size_t at = (static_cast<size_t>(y) * static_cast<size_t>(img.width) + x) * 4;
    return std::pair{img.rgba[at], img.rgba[at + 3]};
  };
  const Image& ink = pack.letters.at('I');
  CHECK((px(ink, 4 + 3 + 3, 14) == std::pair{uint8_t{0xc0}, uint8_t{255}}));  // the bar
  CHECK(px(pack.letters_lit.at('I'), 4 + 3 + 3, 14).first == 0xe0);
  CHECK((px(ink, 4 + 3 - 1, 14) == std::pair{uint8_t{0x2c}, uint8_t{255}}));  // the rim, whole
  CHECK(px(ink, 4 + 3 - 3, 14).second == 63);                                 // fading
  CHECK(px(ink, 4 + 3 - 4, 14).second == 0 && px(ink, 10, 2).second == 0);    // see-through
  const Image& t = pack.letters.at('T');
  bool clear = true;
  for (size_t i = 3; i < t.rgba.size(); i += 4) clear = clear && t.rgba[i] == 0;
  CHECK(clear);
  // The metal is the banner's, shaded to GAME's tag (0x50 to 0x2c); the banner's frame with it.
  CHECK(pack.letters.at('_').rgba[0] == 0x2c);
  CHECK(std::abs(sm::banner_shade(pack) - 44.0f / 80.0f) < 1e-3f);
  // The tag's ends, the space and the letters' cells edge to edge: 19 + 7 x 17 + 3 x 16 + 6 + 13.
  std::vector<float> xs;
  CHECK(sm::plate_layout(pack, "SELECT GAME", &xs) == 19 + 7 * 17 + 3 * 16 + 6 + 13);
  CHECK(xs.size() == 13 && xs[0] == 0 && xs[1] == 19 && xs[2] == 36);
  CHECK(sm::plate_layout(pack, "Ab", nullptr) == 19 + 17 + 14 + 13);
  CHECK(sm::plate_layout(pack, "A!", nullptr) == 0);  // a letter no tag gives
  CHECK(sm::carved_width(art, "games") == 0 && sm::carved_width(pack, "games") == 205);
  CHECK(glyphs(art) == 10 + 5);  // SELECT GAME (no space drawn), DEMOS
  CHECK(glyphs(pack) == 0);

  // A title the pack has no banner for, on a banner of its own: GAME's frame, the plain at least
  // as wide as the pack's (196 px), the letters centred on it; wider for a longer title.
  std::vector<float> bx;
  CHECK(sm::banner_layout(pack, "DEMOS", &bx) == 275);
  CHECK(bx.size() == 5 && bx[0] == 40 + std::floor((196 - (16 + 16 + 17 + 17 + 17)) / 2.0f));
  CHECK(sm::banner_layout(pack, "TEXTURES AND MODELS", nullptr) ==
        40 + 17 * 12 + 16 * 5 + 12 + 8 + 39);
  CHECK(sm::banner_layout(art, "DEMOS", nullptr) == 0);  // no letters cut

  // A page under the root takes its banner; SELECT GAME's title is on a banner and the names on
  // tags: the title's 10 letters over 2 strips of metal, Quake's 5 letters, its ends and
  // a strip, Quake II's 7 letters, its ends and 2 strips (a space draws nothing).
  g.show(host, "options");
  {
    DrawList dl;
    dl.begin(1280, 720);
    g.draw(dl, 1280, 720, 0);
    int n = 0;
    for (const auto& c : dl.cmds()) n += c.box.image == g.art().find("m_banner_options") ? 1 : 0;
    CHECK(n == 1);
  }
  sm::GamesPage page;
  page.set_games({{.id = "q1", .install = "/a"}, {.id = "q2", .install = "/b"}});
  DrawList dl;
  dl.begin(1280, 720);
  page.draw_classic(dl, pack, 1280, 720, 0);
  int pieces = 0;
  for (const auto& c : dl.cmds())
    for (const auto* set : {&pack.letters, &pack.letters_lit})
      for (const sm::Tone tone : {sm::Tone::full, sm::Tone::half, sm::Tone::grey})
        for (const auto& [ch, img] : sm::toned(*set, tone)) pieces += c.box.image == &img ? 1 : 0;
  CHECK(pieces == 12 + 8 + 11);
}

TEST(enhanced_pictures_draw_at_the_classic_sizes) {
  // An upgrade with four times the pixels for the glyph sheet and the main strip; every other
  // picture is the pack's, scaled up nearest to the same density.
  const auto files = sm::fixture_files();
  std::vector<std::string> asked;
  const sm::PictureUpgrade upgrade = [&asked](std::string_view name, int w, int h, Image* out) {
    asked.emplace_back(name);
    if (name != "conchars" && name != "gfx/mainmenu") return uint32_t{0};
    *out = make_image(w * 4, h * 4, {1, 1, 1, 1});
    return uint32_t{4};
  };
  sm::ClassicArt plain, art;
  std::string error;
  CHECK_MSG(sm::load_classic_art(fixture_find(files), &plain, &error), error);
  CHECK_MSG(sm::load_classic_art(fixture_find(files), &art, &error, upgrade), error);
  CHECK(art.density == 4 && plain.density == 1);
  CHECK(art.glyphs.width == 512 && art.glyphs.height == 512);
  // The pictures by the cache's names: the gfx/ pictures under gfx/, the wad's by their own.
  CHECK(std::find(asked.begin(), asked.end(), "gfx/qplaque") != asked.end());
  CHECK(std::find(asked.begin(), asked.end(), "num_0") != asked.end());
  for (std::string_view n : sm::classic_picture_names()) {
    const Image* a = art.find(n);
    const Image* p = plain.find(n);
    CHECK_MSG(a != nullptr && p != nullptr && a->width == 4 * p->width &&
                  art.width_of(*a) == static_cast<float>(p->width),
              std::string(n));
  }
  // The same layout as the pack's own.
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}};
  g.set_art(std::move(art));
  g.show(host, "main");
  const sm::ClassicLayout a = sm::layout_classic(g.main(), g.art(), 1280, 720);
  const sm::ClassicLayout b = sm::layout_classic(g.main(), plain, 1280, 720);
  CHECK(a.items.size() == b.items.size() && a.items[0].w == b.items[0].w);
  DrawList dl;
  dl.begin(1280, 720);
  g.draw(dl, 1280, 720, 0.25);
  for (const std::string& p : g.problems()) CHECK_MSG(false, p);
}

TEST(screenshots_page_looks_through_and_deletes_the_screenshots) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_se_menu_gallery";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  for (const char* name :
       {"shooters_edge-2026-11-05-101500.png", "shooters_edge-2026-11-05-101501.png"}) {
    const std::vector<uint8_t> rgba(size_t{32} * 18 * 4, 200);
    CHECK(ge::lab::write_file((dir / name).string(), ge::lab::encode_png_rgb(32, 18, rgba)));
  }
  World w;
  w.con.add_command("screenshot", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_screenshots(dir.string());
  sm::Host host{.console = &w.con, .maps = {"start"}};
  g.show(host, "options");
  CHECK(!item(g.main(), "options", "screenshots")->disabled);  // lit: the console has `screenshot`
  CHECK(g.main().focus("screenshots"));
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.in_gallery() && g.gallery().count() == 2);
  CHECK(g.gallery().current()->name == "shooters_edge-2026-11-05-101501.png");  // newest first
  for (const auto& [width, height] :
       {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}}) {
    DrawList dl;
    dl.begin(width, height);
    g.draw(dl, width, height, 0);
    for (const std::string& p : g.problems()) CHECK_MSG(false, p);
  }
  MenuInput del;
  del.del = true;
  g.update(del, false, host, 0.016);
  CHECK(g.gallery().mode() == ge::capture::GalleryMode::confirm);
  g.update(accept, false, host, 0.016);
  CHECK(g.gallery().count() == 1 && !fs::exists(dir / "shooters_edge-2026-11-05-101501.png"));
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);
  CHECK(!g.in_gallery() && g.open() && g.main().top().id == "options");
  w.con.execute("menu_screenshots");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.in_gallery());
}

TEST(demos_lists_a_folder_s_recordings_and_plays_one_that_checks) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_se_menu_demos";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "older");
  for (const char* name : {"good.mvd.gz", "bad.dem", "notes.zip", "readme.txt"})
    std::ofstream(dir / name) << name;
  const std::vector<std::string> kExt = {".mvd", ".dem"};
  World w;
  w.con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.demos().set_extensions(kExt);
  g.demos().set_game_places({{"GAME", dir.string()}});
  std::vector<std::string> checked;
  g.demos().set_check([&](const std::string& path, std::string& facts, std::string& why) {
    checked.push_back(path);
    if (path.ends_with("bad.dem")) {
      why = "not a demo: no format starts like this";
      return false;
    }
    facts = "MULTIVIEW";
    return true;
  });
  sm::Host host{.console = &w.con};
  g.show(host);
  CHECK(!item(g.main(), "main", "demos")->disabled);  // lit: the console has `playdemo`
  CHECK(g.main().focus("demos"));
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.in_demos());
  // The game's folder first: `..`, the folder, the two recordings; never the zip of nothing or
  // the readme.
  const auto& rows = g.demos().browser().entries();
  CHECK(rows.size() == 4);
  CHECK(rows[1].name == "older" && rows[1].folder);
  for (const auto& [width, height] :
       {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}}) {
    DrawList dl;
    dl.begin(width, height);
    g.draw(dl, width, height, 0);
    for (const std::string& p : g.problems()) CHECK_MSG(false, p);
  }
  // The arrows to the row named `name`.
  const auto select = [&](std::string_view name) {
    int at = -1;
    for (size_t i = 0; i < rows.size(); i++)
      if (rows[i].name == name) at = static_cast<int>(i);
    CHECK(at >= 0);
    for (int guard = 0; guard < 8 && g.demos().browser().selected() != at; guard++) {
      MenuInput step;
      (g.demos().browser().selected() < at ? step.down : step.up) = true;
      g.update(step, false, host, 0.016);
    }
    CHECK(g.demos().browser().selection()->name == name);
  };
  // A file the check refuses: the reason shown, nothing played, the page still up.
  select("bad.dem");
  g.update(accept, false, host, 0.016);
  CHECK(g.in_demos() && g.take_demo().empty());
  CHECK(g.demos().browser().note().find("not a demo") == 0);
  // One it passes: handed to the window, the menu closed, the folder kept for next time.
  select("good.mvd.gz");
  CHECK(g.demos().browser().note().empty());
  g.update(accept, false, host, 0.016);
  CHECK(!g.open());
  CHECK(g.take_demo() == (dir / "good.mvd.gz").string());
  CHECK(w.con.cvars().find("menu_demo_dir")->value == dir.string());
  // `menu_demos` opens it again, on that folder; BACKSPACE goes up a folder; ESC back to the root.
  w.con.execute("menu_demos");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.in_demos() && g.demos().browser().dir() == dir.string());
  MenuInput del;
  del.del = true;
  g.update(del, false, host, 0.016);
  CHECK(g.demos().browser().dir() == dir.parent_path().string());
  CHECK(g.demos().browser().selection()->name == dir.filename().string());
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);
  CHECK(!g.in_demos() && g.open() && g.main().top().id == "main");
  fs::remove_all(dir, ec);
}

TEST(demos_lists_the_recordings_inside_the_packs_under_a_place_of_their_own) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_se_menu_packed_demos";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "game");
  fs::create_directories(dir / "home");
  World w;
  w.con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.demos().set_extensions({".dem"});
  g.demos().set_game_places({{"GAME", (dir / "game").string()}});
  g.demos().set_player_places({{"HOME", (dir / "home").string()}});
  g.demos().set_packed({{.name = "one.dem", .path = "demos/one.dem", .bytes = 2048},
                        {.name = "two.dem", .path = "demos/two.dem", .bytes = 4096}});
  int checks = 0;
  g.demos().set_check([&](const std::string&, std::string&, std::string&) {
    checks++;
    return true;
  });
  sm::Host host{.console = &w.con};
  w.con.execute("menu_demos");
  g.update({}, false, host, 0.016);
  CHECK(g.in_demos() && !g.demos().in_packs());
  // PACKS stands after the game's places; RIGHT from the game's folder lists it.
  const std::vector<std::string> names = {"GAME", "PACKS", "HOME"};
  CHECK(g.demos().place_names() == names && g.demos().place() == 0);
  MenuInput right, left, down, accept;
  right.right = true, left.left = true, down.down = true, accept.accept = true;
  g.update(right, false, host, 0.016);
  CHECK(g.demos().in_packs() && g.demos().place() == 1 && g.demos().rows().size() == 2);
  for (const auto& [width, height] :
       {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}}) {
    DrawList dl;
    dl.begin(width, height);
    g.draw(dl, width, height, 0);
    for (const std::string& p : g.problems()) CHECK_MSG(false, p);
  }
  // On to the next folder and back; the row chosen in the packs is kept.
  g.update(down, false, host, 0.016);
  g.update(right, false, host, 0.016);
  CHECK(!g.demos().in_packs() && g.demos().place() == 2);
  g.update(left, false, host, 0.016);
  CHECK(g.demos().in_packs() && g.demos().selection()->name == "two.dem");
  // ENTER plays it by its name in the packs, unchecked, and no folder is remembered for it.
  g.update(accept, false, host, 0.016);
  CHECK(!g.open() && g.take_demo() == "demos/two.dem" && checks == 0);
  CHECK(w.con.cvars().find("menu_demo_dir")->value.empty());
  // With nothing packed there is no such place.
  g.demos().set_packed({});
  w.con.execute("menu_demos");
  g.update({}, false, host, 0.016);
  CHECK(g.demos().place_names().size() == 2);
  g.update(right, false, host, 0.016);
  CHECK(!g.demos().in_packs() && g.demos().place() == 1);
  fs::remove_all(dir, ec);
}

TEST(q2_menu_has_its_own_pages_flags_keys_and_in_game_page) {
  World w;
  w.con.add_command("newgame", "", [&w](ge::console::Console&, const ge::console::Args&) {
    w.ran.push_back("newgame");
  });
  w.con.add_command("weapnext", "", [](ge::console::Console&, const ge::console::Args&) {});
  w.con.add_command("use", "", [](ge::console::Console&, const ge::console::Args&) {});
  w.con.add_command("weapon", "", [](ge::console::Console&, const ge::console::Args&) {});
  w.con.cvars().add({.name = "dmflags", .fallback = "0"});
  w.con.cvars().add({.name = "cl_disable_explosions", .fallback = "0"});
  w.con.cvars().add({.name = "cl_noglow", .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .table = &sm::q2_menu()};
  g.set_table(sm::q2_menu());
  for (const char* page :
       {"gameflags", "input", "keys", "morekeys", "moreoptions", "weapons", "sound", "effects",
        "railtrail", "screen", "crosshair", "downloads", "game"})
    CHECK(g.main().page(page) != nullptr);
  // The game page: a skill, then a new game.
  g.show(host, "single");
  CHECK(item(g.main(), "single", "nightmare") != nullptr);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "hard"}, g.main(),
                        host) == sm::Outcome::close);
  CHECK(w.ran.size() >= 2 && w.ran[w.ran.size() - 2] == "sv skill 2" && w.ran.back() == "newgame");
  // A flag row toggles one bit; "allow health" is bit 0 cleared.
  g.show(host, "gameflags");
  CHECK(item(g.main(), "gameflags", "health")->on);
  g.main().page("gameflags")->find("weaponsstay")->on = true;
  sm::apply_event({.kind = EventKind::changed, .page = "gameflags", .item = "weaponsstay"},
                  g.main(), host);
  g.main().page("gameflags")->find("health")->on = false;
  sm::apply_event({.kind = EventKind::changed, .page = "gameflags", .item = "health"}, g.main(),
                  host);
  CHECK(w.ran.back() == "sv dmflags 1");  // the flags go to the server, read from here
  // TEAMPLAY picks two bits from the sixth: by model is 128, read back as its pick.
  g.main().page("gameflags")->find("teams")->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "gameflags", .item = "teams"}, g.main(),
                  host);
  CHECK_MSG(w.ran.back() == "sv dmflags 128", w.ran.back());
  w.con.execute("dmflags 4160");  // by skin, allow exit
  g.show(host, "gameflags");
  CHECK(item(g.main(), "gameflags", "teams")->choice == 1);
  CHECK(item(g.main(), "gameflags", "exit")->on && item(g.main(), "gameflags", "friendly")->on);
  // An inverted client toggle and a bit of a client cvar.
  g.show(host, "effects");
  CHECK(item(g.main(), "effects", "cl_noglow")->on);  // glowing: yes while cl_noglow is 0
  g.main().page("effects")->find("rockets")->on = false;
  sm::apply_event({.kind = EventKind::changed, .page = "effects", .item = "rockets"}, g.main(),
                  host);
  CHECK(w.con.cvars().find("cl_disable_explosions")->value == "2");
  // A key row shows its keys and binds the next one.
  w.con.execute("bind q weapnext; bind mwheelup weapnext");
  g.show(host, "keys");
  CHECK(item(g.main(), "keys", "weapnext")->choices[0] == "mwheelup or q");
  CHECK(item(g.main(), "keys", "inven")->choices[0] == "???");
  CHECK(item(g.main(), "keys", "inven")->disabled);         // no `inven` in this console
  w.con.execute("bind space +jump; bind f1 \"cmd help\"");  // its jump and help computer
  g.show(host, "keys");
  CHECK(item(g.main(), "keys", "up")->choices[0] == "space");
  CHECK(item(g.main(), "keys", "help")->choices[0] == "f1");
  g.show(host, "weapons");
  CHECK(g.main().focus("railgun"));
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.waiting_key());
  g.update({}, false, host, 0.016);
  g.press_key("r", host);
  CHECK(w.con.binds().get(ge::console::BindMode::game, "r") == "weapon 9");  // its number key's
  // ESCAPE in a level opens the in-game page.
  g.hide();
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(g.open() && g.main().top().id == "game");
  // With the help computer up, ESCAPE puts it away and opens nothing.
  g.hide();
  w.con.add_command("putaway", "", [&w](ge::console::Console&, const ge::console::Args&) {
    w.ran.push_back("putaway");
  });
  host.screen_up = true;
  g.update({}, true, host, 0.016);
  CHECK(!g.open() && !w.ran.empty() && w.ran.back() == "putaway");
  // Held on to its first repeat, the in-game page opens after all; let go before, nothing.
  host.escape_held = true;
  for (int i = 0; i < 20; i++) g.update({}, false, host, 0.016);
  CHECK(!g.open());
  for (int i = 0; i < 20; i++) g.update({}, false, host, 0.016);
  CHECK(g.open() && g.main().top().id == "game");
  g.hide();
  g.update({}, true, host, 0.016);
  host.escape_held = false;
  for (int i = 0; i < 40; i++) g.update({}, false, host, 0.016);
  CHECK(!g.open());
}

// Quake II's LOAD lists the autosave, a gap, then fifteen slots; SAVE the fifteen; a slot runs
// `load save<n>` or `save save<n>`.
TEST(q2_load_and_save_list_the_autosave_and_fifteen_slots) {
  World w;
  for (const char* c : {"load", "save"})
    w.con.add_command(c, "", [&w, c](ge::console::Console&, const ge::console::Args& a) {
      w.ran.push_back(std::string(c) + " " + a.rest(0));
    });
  const sm::MenuTable& t = sm::q2_menu();
  Menu m = sm::build_menu(t);
  CHECK(m.page("load")->items.size() == 18);  // the autosave, the gap, 15 and BACK
  CHECK(m.page("save")->items.size() == 16);
  CHECK(m.page("load")->items[0].id == "save0");
  CHECK(m.page("load")->items[1].kind == ge::ui::ItemKind::label);
  CHECK(m.page("save")->items[0].id == "save1" && m.page("save")->items[14].id == "save15");
  const std::vector<std::string> names = sm::slot_names(t);
  CHECK(names.size() == 16 && names[0] == "save0" && names[15] == "save15");
  CHECK(sm::slot_names(sm::classic_menu()).size() == sm::kSaveSlots);
  sm::Host host{.console = &w.con, .table = &t};
  host.saves.assign(names.size(), {});
  host.saves[0] = "the outer base";
  sm::refresh(m, host);
  CHECK(!item(m, "load", "save0")->disabled && item(m, "load", "save0")->text == "the outer base");
  CHECK(item(m, "load", "save1")->disabled);
  m.open("load");
  for (const MenuEvent& e : press(m, "save0")) sm::apply_event(e, m, host);
  m.reset();
  m.open("save");
  for (const MenuEvent& e : press(m, "save15")) sm::apply_event(e, m, host);
  CHECK(w.ran.size() == 2 && w.ran[0] == "load save0" && w.ran[1] == "save save15");
}

// The video mode row: windowed, then each mode vid_modelist offers; a mode picked writes its
// number.
TEST(q2_video_mode_lists_the_modes_and_writes_the_number) {
  World w;
  w.con.cvars().add({.name = "vid_fullscreen", .fallback = "0"});
  w.con.cvars().add({.name = "vid_modelist",
                     .fallback = "desktop 1280x720@60 1920x1080@144",
                     .kind = ge::console::CvarKind::text});
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .table = &sm::q2_menu()};
  g.set_table(sm::q2_menu());
  w.con.execute("vid_fullscreen 2");
  g.show(host, "video");
  const ge::ui::Item* row = item(g.main(), "video", "vid_fullscreen");
  CHECK(row != nullptr);
  if (row == nullptr) return;
  CHECK(row->choices.size() == 4);
  CHECK(row->choices[0] == "windowed" && row->choices[1] == "desktop" &&
        row->choices[3] == "1920x1080@144");
  CHECK(row->choice == 2);
  g.main().page("video")->find("vid_fullscreen")->choice = 3;
  sm::apply_event({.kind = EventKind::changed, .page = "video", .item = "vid_fullscreen"}, g.main(),
                  host);
  CHECK(w.con.cvars().find("vid_fullscreen")->value == "3");
  g.main().page("video")->find("vid_fullscreen")->choice = 0;
  sm::apply_event({.kind = EventKind::changed, .page = "video", .item = "vid_fullscreen"}, g.main(),
                  host);
  CHECK(w.con.cvars().find("vid_fullscreen")->value == "0");
}

// Quake's setup page shows its figure (menuplyr) in the shirt and pants its rows hold: the shirt's
// shades take the chosen row's (a row from 128 up runs the other way), the rest stay.
TEST(setup_shows_the_figure_in_the_chosen_colours) {
  const auto files = sm::fixture_files();
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_classic_art(fixture_find(files), &art, &error), error);
  const ge::ui::Image* fig = art.player_in(4, 12);
  CHECK(fig != nullptr);
  if (fig == nullptr) return;
  const auto px = [&](int x, int y) {
    const uint8_t* p = &fig->rgba[static_cast<size_t>(y * fig->width + x) * 4];
    return std::array<int, 4>{p[0], p[1], p[2], p[3]};
  };
  const auto pal = [&](int k) {
    const ge::ui::Color c = art.colour(k);
    return std::array<int, 4>{static_cast<int>(std::lround(c.r * 255)),
                              static_cast<int>(std::lround(c.g * 255)),
                              static_cast<int>(std::lround(c.b * 255)), 255};
  };
  CHECK(px(0, 0)[3] == 0);      // see-through
  CHECK(px(8, 10) == pal(64));  // the shirt's first shade: row 4's first
  CHECK(px(38, 10) == pal(64 + 15));
  CHECK(px(8, 40) == pal(192 + 15));  // the pants' first shade: row 12, from its far end
  CHECK(px(38, 40) == pal(192));
  CHECK(art.player_in(4, 12) == fig);  // kept while the colours stay
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con};
  g.set_art(art);
  g.show(host, "setup");
  DrawList dl;
  dl.begin(640, 400);
  g.draw(dl, 640, 400, 0.25);
  CHECK(g.problems().empty());
}

// A web list of servers in sb_masters: the binary list's 6-byte records and the text list's lines
// read into the browser's list; one that fails said in the game's words.
TEST(the_game_sets_the_menus_size) {
  sm::ClassicArt art;  // by the window: the largest whole number that fits 1920 x 1080
  CHECK(sm::classic_screen(art, 1920, 1080).scale == 5);
  art.scale = 2;  // Quake II's ui_scale 2: twice the game's own size, centred
  const sm::ClassicLayout l = sm::classic_screen(art, 1920, 1080);
  CHECK(l.scale == 2 && l.x == 640 && l.y == 340);
  art.scale = 0.5f;  // never smaller than the game's own
  CHECK(sm::classic_screen(art, 1920, 1080).scale == 1);
  sm::GameMenu menu;  // the setting outlives the game's pictures
  menu.menu_scale() = 3;
  menu.set_art(sm::ClassicArt{});
  CHECK(menu.menu_scale() == 3);
}

TEST(the_ruleset_row_offers_the_games_book) {
  // Quake II keeps it on MORE OPTIONS, its OPTIONS holding the game's own rows.
  const auto check = [](const shooters_edge::menu::MenuTable& table,
                        std::span<const ge::console::Ruleset> book) {
    const shooters_edge::menu::Entry* row = nullptr;
    for (const shooters_edge::menu::Entry& e : table.entries)
      if ((e.page == "options" || e.page == "moreoptions") && e.id == "ruleset") row = &e;
    CHECK(row != nullptr && row->needs == "ruleset");
    if (row == nullptr) return;
    CHECK(row->choices.size() == book.size());
    for (size_t i = 0; i < book.size() && i < row->choices.size(); ++i)
      CHECK(row->choices[i].value == book[i].name);
  };
  check(shooters_edge::menu::classic_menu(), ge::classic::qw_rulesets());
  check(shooters_edge::menu::q2_menu(), ge::classic::q2_rulesets());
}

TEST(classic_remix_is_one_page_of_the_cr_settings) {
  World w;
  using K = ge::console::CvarKind;
  w.con.cvars().add({"cr_enabled", "0", 0, "", K::boolean});
  w.con.cvars().add({"cr_expansions", "1", 0, "", K::boolean});
  w.con.cvars().add({"cr_items", "", 0, "", K::text});
  Menu m = sm::build_menu();
  sm::Host host{.console = &w.con};
  sm::refresh(m, host);
  CHECK(!item(m, "options", "remix")->disabled);
  CHECK(item(m, "remix", "cr_expansions")->choice == 1);  // ON
  CHECK(!item(m, "remix", "cr_items")->disabled);
  m.open("remix");
  CHECK(m.focus("cr_items"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(w.con.cvars().find("cr_items")->value == "q1");
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(w.con.cvars().find("cr_items")->value == "q2");
  // Past QUAKE II it wraps back to the game's own: the cvar set to nothing, not shown.
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(w.con.cvars().find("cr_items")->value.empty());
}
