// Shooter's Edge's main menu (games/shooters_edge/menu): the classic pages and their rows; a row
// dimmed while the console knows nothing it needs and lit once it does; Quake's episodes and the
// host page; the quit box; a setting read from its cvar and written by a console line; NEW GAME's
// START running the rules and the map, cooperative and ranked; ESCAPE opening the menu and going
// back out of it; Quake's menu words; every press's sound.
//
// ge:summary Tests the main menu: pages, dimming by the console, cvars, START, ESCAPE, sounds
// ge:keywords test menu main-menu dimmed cvar console new-game start escape episodes quit-box
// ge:keywords menu-sound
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
#include "hops/forward/routes.hpp"
#include "lab/png.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/transport.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q1/menu/q1_carved_letters.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q2/menu/q2_plate_letters.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/raster.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace sm = shooters_edge::menu;

using namespace ge::ui;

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

}  // namespace

TEST(menu_has_the_classic_pages_and_rows) {
  const Menu m = sm::build_menu();
  const Page& root = *m.page("main");
  CHECK(root.items.size() == 7);  // no HELP: its pages show only at the free episode's end
  const char* rows[] = {"games", "single", "multi", "demos", "films", "options", "quit"};
  for (size_t i = 0; i < 7; i++) CHECK(root.items[i].id == rows[i]);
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

TEST(films_lists_the_movies_folder_and_plays_or_saves_one) {
  World w;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_films_page_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir / "movies" / "stills");
  for (const char* f : {"night duel.ges", "arena.gesz", "arena.ges", "arena.mp4"})
    std::ofstream(dir / "movies" / f) << "movie";
  w.con.set_search_path({dir});
  for (const char* c : {"movie_play", "movie_save"})
    w.con.add_command(c, "", [&w, c](ge::console::Console&, const ge::console::Args& a) {
      w.ran.push_back(std::string(c) + "|" + a[1] + (a.size() > 2 ? "|" + a[2] : ""));
    });
  for (const sm::MenuTable* table : {&sm::classic_menu(), &sm::q2_menu()}) {
    w.ran.clear();
    sm::Host host{.console = &w.con, .table = table};
    Menu m = sm::build_menu(*table);
    sm::refresh(m, host);
    const auto go = [&](std::string_view id) {
      sm::Outcome last = sm::Outcome::none;
      for (const MenuEvent& e : press(m, id))
        if (const sm::Outcome o = sm::apply_event(e, m, host); o != sm::Outcome::none) last = o;
      return last;
    };
    go("films");
    CHECK(m.top().id == "films");
    CHECK(m.top().items.size() == 3);  // two films, once each, and BACK
    CHECK(m.top().items[0].text == "arena" && m.top().items[1].text == "night duel");
    go("film:night duel");
    CHECK(m.top().id == "film" && item(m, "film", "name")->text == "night duel");
    sm::refresh(m, host);
    CHECK(go("play") == sm::Outcome::close && go("editor") == sm::Outcome::close);
    CHECK(w.ran.size() == 2 && w.ran[0] == "movie_play|night duel" &&
          w.ran[1] == "movie_save|night duel|editor");
  }
  std::filesystem::remove_all(dir);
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
  CHECK_MSG(
      !item(m, "host", "sv_hostname")->disabled && item(m, "host", "sv_hostname")->entry == "Arena",
      item(m, "host", "sv_hostname")->entry);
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

TEST(escape_on_the_first_page_of_a_menu_that_stays_does_nothing) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start"}, .stays = true};
  g.update({}, true, host, 0.016);
  CHECK(g.open() && g.main().top().id == "main");
  (void)g.take_cue();
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);  // nothing loaded: the page stays, no frame without it
  CHECK(g.open() && g.main().top().id == "main");
  CHECK(g.take_cue() == ge::ui::MenuCue::none);  // and unheard
  MenuInput down;
  down.down = true;
  MenuInput accept;
  accept.accept = true;
  g.update(down, false, host, 0.016);
  g.update(accept, false, host, 0.016);  // SINGLE PLAYER
  CHECK(g.main().top().id == "single");
  g.update(back, false, host, 0.016);  // a page under it still backs out to the first
  CHECK(g.open() && g.main().top().id == "main");
  host.stays = false;  // a level loaded: ESCAPE puts the menu away again
  g.update(back, false, host, 0.016);
  CHECK(!g.open());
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
