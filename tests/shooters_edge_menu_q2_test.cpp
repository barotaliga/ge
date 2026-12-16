// Shooter's Edge's main menu for Quake II: drawn in its plates and banners; its own pages, flags,
// keys and in-game page; LOAD and SAVE with the autosave and fifteen slots; VIDEO's modes.
//
// ge:summary Tests the main menu for Quake II: plates and banners, its pages, slots, video modes
// ge:keywords test menu q2 plates banners dmflags load save autosave video-mode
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
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/q1/menu/q1_carved_letters.hpp"
#include "shooters_edge/q1/menu/q1_menu.hpp"
#include "shooters_edge/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"
#include "shooters_edge/q2/menu/q2_plate_letters.hpp"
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
  art.game = "q2";  // what Quake II's adapter says of its plates
  art.screen = 240;
  art.game_rows = {.name = 32, .ease = 12, .edition = 2};
  CHECK(art.of("q2") && !art.loaded() && art.menu_ready());
  CHECK(art.screen_height() == 240);
  CHECK(sm::banner_of("options") == "m_banner_options" && sm::banner_of("help").empty());

  // Every page reads on the 320 x 240 screen; the root a plate a row, 36 classic px apart.
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}, .table = &sm::q2_menu()};
  g.set_table(sm::q2_menu());
  g.set_art(art);
  CHECK(g.classic());
  for (const char* page : {"main", "single", "multi", "options", "video", "quit", "games"}) {
    g.show(host, page);
    DrawList dl;
    dl.begin(1280, 720);
    g.draw(dl, 1280, 720, 0.25);
    for (const std::string& p : g.problems()) CHECK_MSG(false, std::string(page) + ": " + p);
  }
  g.show(host, "main");
  const sm::ClassicLayout l = sm::q2_root_layout(g.main(), art, 1280, 720);
  CHECK(!l.strip && l.scale == 3);
  CHECK(l.items[1].y - l.items[0].y == 108);
  CHECK(l.items[1].w == 99 * 3);  // SINGLE PLAYER is Quake II's GAME plate
  for (const Rect& r : l.items) CHECK(r.w <= 0 || (r.y >= 0 && r.bottom() <= 720));

  // SELECT GAME built from the plates only where they were measured: elsewhere in
  // big glyphs.
  const auto glyphs = [&](const sm::ClassicArt& a) {
    DrawList dl;
    dl.begin(1280, 720);
    sm::draw_q2_root(sm::ClassicPen{dl, a, sm::q2_root_layout(g.main(), a, 1280, 720)},
                     g.main().top(), 0);
    int n = 0;
    for (const auto& c : dl.cmds()) n += c.box.image == &a.glyphs ? 1 : 0;
    return n;
  };
  sm::ClassicArt pack = art;
  pack.strip_print = sm::kPlatePrint;
  sm::cut_plate_letters(&art);  // not the measured plates: nothing cut
  CHECK(art.letters.empty() && art.letters_lit.empty());
  sm::cut_plate_letters(&pack);
  pack.pages = &sm::q2_classic_pages();  // its words on tags, as its menu stamps them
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
  CHECK(glyphs(art) == 10);  // SELECT GAME (no space drawn): the one root row with no plate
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
  CHECK(sm::slot_names(sm::q1_menu()).size() == sm::kSaveSlots);
  CHECK(sm::slot_names(sm::classic_menu()).empty());  // the shell has no saves of its own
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
  const auto files = sm::q1_menu_fixture_files();
  sm::ClassicArt art;
  std::string error;
  CHECK_MSG(sm::load_q1_menu_art(fixture_find(files), &art, &error), error);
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
