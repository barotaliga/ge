// Shooter's Edge's main menu, page by page: CUSTOMIZE CONTROLS binding the next key; brightness;
// classic enhance in the console; SELECT GAME; the classic pictures read from a pack's files and
// the pages' title pictures; a classic game's console; LOAD and SAVE's slots; SETUP's hostname and
// figure; a long page scrolling to its focus; both looks laying every page out clean; `cr_menu se`;
// the menu's size; the ruleset row; classic remix's one page.
//
// ge:summary Tests the main menu's pages: controls, pictures, load and save, setup, both looks,
// ge:summary remix
// ge:keywords test menu customize-controls brightness select-game classic-pictures load save setup
// ge:keywords scroll layout ruleset remix
// ge:skill ui testing

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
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
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/q1/menu/q1_carved_letters.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_look.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q2/menu/q2_plate_letters.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu_controls.hpp"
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

sm::FindFile fixture_find(const std::map<std::string, std::vector<uint8_t>, std::less<>>& files) {
  return [&files](std::string_view path, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(path);
    if (it == files.end()) return {};
    return it->second;
  };
}

}  // namespace

TEST(customize_controls_shows_the_binds_and_binds_the_next_key) {
  World w;
  w.con.add_button("forward", "");
  w.con.add_button("jump", "");
  w.con.execute("bind w +forward; bind up +forward; bind space +jump");
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con};
  CHECK(sm::bound_keys(w.con, "+forward") == (std::vector<std::string>{"up", "w"}));
  CHECK(ge::ui::keys_label(sm::bound_keys(w.con, "+forward")) == "UP, W");
  CHECK(ge::ui::keys_label({}) == "---");
  g.show(host, "controls");
  CHECK(item(g.main(), "controls", "c1")->choices[0] == "UP, W");  // MOVE FORWARD
  CHECK(item(g.main(), "controls", "c0")->disabled);               // no +attack button here
  CHECK(g.main().focus("c5"));                                     // JUMP
  // The look keys close the page: look up and down, center view, mouse and keyboard look.
  CHECK(item(g.main(), "controls", "c21")->text == "LOOK UP");
  CHECK(item(g.main(), "controls", "c23")->text == "CENTER VIEW");
  CHECK(item(g.main(), "controls", "c25")->text == "KEYBOARD LOOK");
  // The weapon steps are two rows, and a key bound by Quake's impulse is the row's key too.
  CHECK(item(g.main(), "controls", "c10")->text == "NEXT WEAPON");
  CHECK(item(g.main(), "controls", "c11")->text == "PREV WEAPON");
  w.con.execute("bind pgdn \"impulse 10\"; bind ] weapnext; bind [ \"impulse 12\"");
  CHECK(sm::bound_keys(w.con, "weapnext") == (std::vector<std::string>{"]", "pgdn"}));
  CHECK(sm::bound_keys(w.con, "weapprev") == std::vector<std::string>{"["});
  sm::unbind_control(w.con, "weapnext");
  CHECK(sm::bound_keys(w.con, "weapnext").empty());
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
  // BACKSPACE on the row clears it, with no key asked for first.
  g.update({.erase = true}, false, host, 0.016);
  CHECK(!g.waiting_key() && sm::bound_keys(w.con, "+jump").empty());
  // A third key replaces both; BACKSPACE clears; ESCAPE leaves the move as it was.
  CHECK(sm::bind_control(w.con, "+jump", "e"));
  CHECK(sm::bound_keys(w.con, "+jump") == std::vector<std::string>{"e"});
  CHECK(!sm::bind_control(w.con, "+jump", "nosuchkey"));
  g.update(accept, false, host, 0.016);
  g.update({}, false, host, 0.016);
  g.press_key("escape", host);
  CHECK(sm::bound_keys(w.con, "+jump") == std::vector<std::string>{"e"});
  g.update(accept, false, host, 0.016);
  g.update({}, false, host, 0.016);
  g.press_key("backspace", host);
  CHECK(sm::bound_keys(w.con, "+jump").empty());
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
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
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
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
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
  // The cursor starts on the game playing; ENTER opens its own list, and ENTER on the original
  // playing goes back to the root.
  MenuInput accept, back;
  accept.accept = true;
  back.back = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.in_games() && g.games().game() == "q1");
  g.update(accept, false, host, 0.016);
  CHECK(!g.in_games() && g.main().top().id == "main");
  CHECK(!g.take_game().asked);
  // The other game with a kept install: the window is asked to open it.
  g.show(host, "games");
  MenuInput down;
  down.down = true;
  g.update(down, false, host, 0.016);
  g.update(accept, false, host, 0.016);
  CHECK(!g.take_game().asked && g.games().game() == "q2");
  g.update(accept, false, host, 0.016);
  sm::GameMenu::GameAsk ask = g.take_game();
  CHECK(ask.asked && !ask.browse && ask.id == "q2" && ask.install == "/b/game");
  CHECK(!g.take_game().asked);  // once
  // ESCAPE back to the games, on the game left; ADD GAME, the last row: the folder chooser.
  g.update(back, false, host, 0.016);
  CHECK(g.in_games() && g.games().game().empty() && g.games().selected() == 1);
  g.update(down, false, host, 0.016);
  g.update(accept, false, host, 0.016);
  ask = g.take_game();
  CHECK(ask.asked && ask.browse && ask.id.empty());
}

TEST(classic_pictures_are_read_from_the_packs_files) {
  const auto files = sm::q1_menu_fixture_files();
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_q1_menu_art(fixture_find(files), &art, &error), error);
  CHECK(art.loaded());
  CHECK(art.glyphs.width == 128 && art.glyphs.height == 128);
  for (std::string_view n : sm::q1_menu_picture_names())
    CHECK_MSG(art.find(n) != nullptr, std::string(n));
  CHECK(sm::help_pages(art) == 0);  // no game's look turns them
  art.pages = &sm::q1_classic_pages();
  CHECK(sm::help_pages(art) == 6);
  // Without the main strip the pack offers no classic look.
  auto lacking = files;
  lacking.erase("gfx/mainmenu.lmp");
  CHECK(!sm::load_q1_menu_art(fixture_find(lacking), &art, &error));
  CHECK(error.find("mainmenu") != std::string::npos);
}

// LOAD, SAVE and CUSTOMIZE CONTROLS are titled in the pack's own pictures, as the other pages.
TEST(classic_load_save_and_controls_pages_wear_their_title_pictures) {
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_q1_menu_art(fixture_find(sm::q1_menu_fixture_files()), &art, &error), error);
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con, .maps = {"start"}};
  host.table = &g.set_table(sm::q1_menu());  // the pictures are Quake's: its titles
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
  const auto files = sm::q1_menu_fixture_files();
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_q1_menu_art(fixture_find(files), &art, &error), error);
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
  Menu m = sm::build_menu(sm::q1_menu());  // Quake's slot pages
  sm::Host host{.console = &w.con, .table = &sm::q1_menu()};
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

TEST(setup_takes_the_hostname_typed_on_its_row) {
  World w;
  w.con.cvars().add({"sv_hostname", "Shooter's Edge", 0, "", ge::console::CvarKind::text});
  w.con.cvars().set("sv_hostname", "Den", ge::console::Source::local);
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con};
  g.show(host, "setup");
  const auto* row = item(g.main(), "setup", "hostname");
  CHECK(row != nullptr && row->entry == "Den");
  CHECK(g.main().page("setup")->items[0].id == "hostname");  // the first row, as Quake's
  CHECK(g.main().focus("hostname") && g.wants_text());
  g.update({.typed = " 2"}, false, host, 0.016);
  CHECK(w.con.cvars().find("sv_hostname")->value == "Den");  // written when the page is left
  g.update({.back = true}, false, host, 0.016);
  CHECK(w.con.cvars().find("sv_hostname")->value == "Den 2" && !g.wants_text());
}

TEST(a_classic_page_longer_than_the_screen_scrolls_to_its_focus) {
  const auto files = sm::q1_menu_fixture_files();
  World w;
  for (const char* b : {"forward", "lookup", "klook"}) w.con.add_button(b, "");
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con};
  sm::ClassicArt art;
  std::string error;
  CHECK(sm::load_q1_menu_art(fixture_find(files), &art, &error));
  g.set_art(art);
  g.show(host, "controls");
  for (const char* row : {"c1", "c25", "c21", "c1"}) {
    CHECK(g.main().focus(row));
    DrawList dl;
    dl.begin(640, 400);
    g.draw(dl, 640, 400, 0.25);
    CHECK_MSG(g.problems().empty(), row);
  }
}

// `cr_menu se`: Shooter's Edge's own menus in a game that has its own, at once and back, over the
// game's own page in a level too; nothing set, or another game named, leaves the game's own.
TEST(cr_menu_se_draws_our_own_menus_in_any_game) {
  const auto files = sm::q1_menu_fixture_files();
  for (const sm::MenuTable* table : {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()}) {
    World w;
    std::string menu;
    w.con.cvars().bind({.name = "cr_menu", .kind = ge::console::CvarKind::text}, &menu);
    const auto set = [&](std::string_view to) {
      w.con.cvars().set("cr_menu", to, ge::console::Source::local);
    };
    sm::GameMenu g;
    g.add_cvars(w.con);
    w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
    sm::Host host{.console = &w.con, .maps = {"start"}, .table = &g.set_table(*table)};
    sm::ClassicArt art;
    std::string error;
    CHECK(sm::load_q1_menu_art(fixture_find(files), &art, &error));
    g.set_art(art);
    CHECK_MSG(g.classic(), std::string(table->game));
    // Every page of the game's lays out clean in it, on a window and on a phone held upright.
    set("se");
    CHECK_MSG(!g.classic(), std::string(table->game));
    std::set<std::string> pages;
    for (const sm::PageTitle& p : table->pages) pages.insert(std::string(p.id));
    CHECK(pages.contains("main"));
    for (const std::string& page : pages) {
      g.show(host, page);
      for (const auto& [width, height] : {std::pair{1280, 720}, std::pair{390, 844}}) {
        DrawList dl;
        dl.begin(width, height);
        g.draw(dl, width, height, 0.25);
        CHECK_MSG(dl.size() > 0, page);
        std::string where(table->game);
        where.append(" ").append(page).append(": ");
        for (const std::string& p : g.problems()) {
          std::string message = where;
          CHECK_MSG(false, message.append(p));
        }
      }
    }
    // The page over a level stays up while the look under it changes.
    g.show(host, table->in_level.empty() ? "main" : table->in_level);
    const std::string up = g.main().top().id;
    for (const auto& [to, classic] : {std::pair{"", true}, std::pair{"se", false},
                                      std::pair{"q2", true}, std::pair{"", true}}) {
      set(to);
      CHECK_MSG(g.classic() == classic, to);
      CHECK(g.open() && g.main().top().id == up);
    }
  }
}

// The page that names whose menus are drawn offers Shooter's Edge's in every game of the build: a
// game ported anew is held to it as soon as its row is in.
TEST(every_game_s_menu_offers_shooters_edge_s_menus) {
  namespace cl = shooters_edge::client;
  CHECK(!cl::client_modules().empty());
  for (const cl::ClientModule* m : cl::client_modules()) {
    const cl::GameAdapter& game = cl::adapter_of(std::string_view(m->id));
    int offered = 0;
    for (const sm::Entry& e : game.menu(game).entries)
      if (e.id == "cr_menu")
        for (const auto& choice : e.choices) offered += choice.value == "se" ? 1 : 0;
    CHECK_MSG(offered == 1, std::string(m->id) +
                                ": no row of its menu sets cr_menu se; next: give its table the "
                                "shared CLASSIC REMIX page (menu/main_menu_table.cpp's)");
  }
}

TEST(both_looks_lay_every_page_out_clean) {
  const auto files = sm::q1_menu_fixture_files();
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}, .table = &sm::q1_menu()};
  g.set_table(sm::q1_menu());
  host.saves = {"", "the hall, kills 3/12", "a line longer than the label column holds"};
  sm::ClassicArt art;
  std::string error;
  CHECK(sm::load_q1_menu_art(fixture_find(files), &art, &error));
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
  const sm::ClassicLayout l = sm::q1_strip_layout(g.main(), art, 1280, 720);
  CHECK(l.strip && l.scale == 3);
  CHECK(l.items[1].y - l.items[0].y == 60);
  // SELECT GAME, DEMOS and FILMS have no words in the strip: each its own band, the strip's rows
  // in between and after.
  CHECK(l.bands[0] == -1 && l.bands[1] == 0 && l.bands[2] == 1 && l.bands[3] == -1 &&
        l.bands[4] == -1 && l.bands[5] == 2);
  CHECK(l.items[4].y - l.items[3].y == 60);

  // DEMOS and SELECT GAME set in the strips' own letters, each cut into its own picture, only on
  // the strips the cuts were measured on: the stand-in's strips have another print, so no letter
  // is cut and the rows fall back to the glyphs; with the pack's print, a picture a letter.
  CHECK(art.strip_print != 0 && art.letters.empty());
  const auto letters = [](const sm::ClassicArt& a, const DrawList& dl) {
    int n = 0;
    for (const auto& c : dl.cmds())
      for (const auto& [ch, img] : a.letters) n += c.box.image == &img ? 1 : 0;
    return n;
  };
  const auto root = [&](const sm::ClassicArt& a, const ge::ui::Image* img) {
    DrawList dl;
    dl.begin(1280, 720);
    CHECK(sm::q1_classic_pages().draw(dl, g.main(), a, {.width = 1280, .height = 720}, nullptr));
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
  pack.pages =
      &sm::q1_classic_pages();       // its words in the strips' letters, as its menu stamps them
  CHECK(pack.letters.size() == 52);  // A to Z and a to z: 15 cut, the rest carved
  // Every letter its own columns, on the 24 px line (the tails below the 20 px row).
  for (const auto& [ch, img] : pack.letters) CHECK(img.height == 24 && img.width > 0);
  CHECK(root(art, nullptr).second == 0);
  CHECK(root(pack, nullptr).second ==
        5 + 5 + 10);  // DEMOS, FILMS, SELECT GAME (the space no picture)
  CHECK(root(pack, &pack.glyphs).first < root(art, &art.glyphs).first);
  CHECK(sm::carved_text_width(pack, "Demos") > 0 && sm::carved_text_width(pack, "Demos!") == 0);

  // SELECT GAME's title: a picture a letter; the games under it are rows of the glyph sheet.
  const auto names = [&](const sm::ClassicArt& a) {
    sm::GamesPage page;
    page.set_games({{.id = "q1", .install = "/a"}, {.id = "q2", .install = "/b"}});
    DrawList dl;
    dl.begin(1280, 720);
    sm::ClassicArt quake = a;
    quake.pages = &sm::q1_classic_pages();  // Quake's titles, as its menu stamps them
    page.draw_classic(dl, quake, 1280, 720, 0);
    return letters(quake, dl);
  };
  CHECK(names(art) == 0);
  CHECK(names(pack) == 10);

  // A speck a letter's box catches of a neighbour is left out: the u here a 5 px square (its rim
  // round it) and a 2 px speck beside it in Quit's u box.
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
  CHECK(specks.letters.count('u') == 1 && specks.letters.at('u').width == 7);
  CHECK(specks.letters.count('i') == 0);  // Quit's i box holds nothing here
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
      if ((e.page == "options" || e.page == "moreoptions" || e.page == "prefs") &&
          e.id == "ruleset")
        row = &e;
    CHECK(row != nullptr && row->needs == "ruleset");
    if (row == nullptr) return;
    CHECK(row->choices.size() == book.size());
    for (size_t i = 0; i < book.size() && i < row->choices.size(); ++i)
      CHECK(row->choices[i].value == book[i].name);
  };
  check(shooters_edge::menu::classic_menu(), ge::classic::qw_rulesets());
  check(shooters_edge::menu::q2_menu(), ge::classic::q2_rulesets());
  check(shooters_edge::menu::q3_menu(), ge::classic::competition_rulesets());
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
  for (const char* next : {"q3", "rtcw"}) {
    for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
    CHECK(w.con.cvars().find("cr_items")->value == next);
  }
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(w.con.cvars().find("cr_items")->value == "se");  // SHOOTER'S EDGE's own
  // Past it, it wraps back to the game's own: the cvar set to nothing, not shown.
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(w.con.cvars().find("cr_items")->value.empty());
}

// The figures and the sounds may be any game's.
TEST(classic_remix_offers_the_games_each_part_can_wear) {
  Menu m = sm::build_menu();
  const auto offers = [&](const char* id, const char* name) {
    const Item* row = item(m, "remix", id);
    return row != nullptr && std::ranges::count(row->choices, std::string(name)) == 1;
  };
  CHECK(offers("cr_player", "QUAKE III ARENA"));
  CHECK(offers("cr_player", "WOLFENSTEIN"));
  CHECK(offers("cr_physics", "WOLFENSTEIN"));
  CHECK(offers("cr_sounds", "QUAKE II"));
  CHECK(offers("cr_sounds", "WOLFENSTEIN"));
  CHECK(offers("cr_sounds", "QUAKE III ARENA"));
  for (const char* row : {"cr_menu", "cr_crosshair"})
    for (const char* game : {"QUAKE", "QUAKE II", "QUAKE III ARENA", "WOLFENSTEIN"})
      CHECK(offers(row, game));
  CHECK(std::ranges::count(sm::remix_choices(), "q3", &sm::Choice::value) == 1);
}

TEST(a_row_shows_what_its_setting_is_whoever_set_it_and_dims_while_it_is_held) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con};
  g.show(host, "video");
  const Item* hud = item(g.main(), "video", "hud_style");
  CHECK(hud != nullptr && !hud->disabled);
  if (hud == nullptr) return;
  const int classic = hud->choice;
  w.con.execute("hud_style modern");  // over the open page
  g.update({}, false, host, 0.016);
  CHECK(hud->choice != classic);
  // Held (classic mode, a league's rules): the value in use is shown, and no press changes it.
  ge::console::CvarLock lock;
  lock.owner = "test";
  lock.why = "held";
  lock.value = "classic";
  w.con.cvars().lock("hud_style", std::move(lock));
  g.update({}, false, host, 0.016);
  CHECK(hud->choice == classic && hud->disabled);
  w.con.cvars().unlock("test");
  g.show(host, "video");
  CHECK(!hud->disabled);
}

// The first start with no game's files: SELECT GAME open by itself with the window's note, kept
// until the player picks.
TEST(the_first_start_opens_select_game_with_its_note) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  sm::Host host{.console = &w.con};
  g.games().set_lister([] { return std::vector<sm::GameRow>{}; });
  g.show_setup(host, "No game was found.");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.in_games());
  CHECK(g.games().note() == "No game was found.");
  g.set_game("");  // a game opened, however it was picked: the note is about none
  CHECK(g.games().note().empty());
}

// One game's own build: the root keeps the game's own rows, and GAME FOLDER sits last on OPTIONS
// above BACK, opening SELECT GAME's page.
TEST(one_games_build_finds_its_folder_from_options_not_the_root) {
  for (const sm::MenuTable* t : {&sm::classic_menu(), &sm::q1_menu(), &sm::q2_menu()}) {
    ge::ui::Menu m = sm::build_menu(*t, false);
    CHECK(m.page("main")->find("games") == nullptr);
    const ge::ui::Page& o = *m.page("options");
    const auto at = std::find_if(o.items.begin(), o.items.end(),
                                 [](const ge::ui::Item& i) { return i.id == "games"; });
    CHECK(at != o.items.end() && at->text == "GAME FOLDER");
    if (at != o.items.end() && at + 1 != o.items.end()) CHECK(at[1].kind == ItemKind::back);
    CHECK(sm::build_menu(*t, true).page("options")->find("games") == nullptr);
  }
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_select_game(false);
  sm::Host host{.console = &w.con};
  g.games().set_lister([] { return std::vector<sm::GameRow>{}; });
  g.show(host, "options");
  g.main().focus("games");
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.in_games());
}
