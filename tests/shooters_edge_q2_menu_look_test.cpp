// Quake II's pages in their own places (games/shooters_edge/q2/menu/q2_menu_look.hpp): GAME's rows
// centred down the screen and written from 16 px left of the middle, the gap kept; LOAD's slots
// from 58 px above the middle, the autosave apart; QUIT the quit picture alone with no row to
// point at; CREDITS climbing from the window's foot; a page it does not place left to the shared
// layout; the table's own rows (QUIT asks, MULTIPLAYER's three rows then more...).
//
// ge:summary Tests Quake II's menu pages drawn in their own places
// ge:keywords test q2-menu quake-ii layout rows credits quit classic-pages
// ge:skill ui testing
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "assets/pcx.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"
#include "ui/draw.hpp"
#include "vfs/search.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

sm::ClassicArt art() {
  sm::ClassicArt a;
  a.glyphs = make_image(128, 128, hex(0xffffff));
  a.pictures.emplace("m_main_game", make_image(120, 32, hex(0x2c2c2c)));
  a.pictures.emplace("m_banner_game", make_image(274, 32, hex(0x2c2c2c)));
  a.pictures.emplace("m_banner_load_game", make_image(274, 32, hex(0x2c2c2c)));
  a.pictures.emplace("quit", make_image(320, 240, hex(0x2c2c2c)));
  a.game = "q2";  // what Quake II's adapter says of its plates
  a.screen = 240;
  return a;
}

constexpr int kW = 640, kH = 480;

struct Drawn {
  bool own = false;
  std::vector<Rect> hits;
  DrawList list;
};

Drawn draw(Menu& m, std::string_view page, double shown = 0) {
  m.open(page);
  Drawn d;
  d.list.begin(kW, kH);
  const sm::ClassicArt a = art();
  d.own = sm::q2_classic_pages().draw(d.list, m, a, {kW, kH, 0, shown, true}, &d.hits);
  return d;
}

// The classic px of a window px, measured from the screen's middle.
float from_mid_x(const sm::ClassicLayout& l, float x) { return (x - l.x) / l.scale - 160; }
float from_mid_y(const sm::ClassicLayout& l, float y) { return (y - l.y) / l.scale - 100; }

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p != nullptr ? p->find(id) : nullptr;
}

}  // namespace

TEST(q2_game_page_stands_centred_with_its_gap_and_credits) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "single");
  CHECK(d.own);
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  const Page& p = *m.page("single");
  // easy .. nightmare, load, save, credits: seven rows 10 apart, BACK not drawn, centred.
  CHECK(p.items.size() == 8 && p.items[6].id == "credits" && p.items[7].kind == ItemKind::back);
  CHECK(d.hits[7].w == 0);
  CHECK(from_mid_y(l, d.hits[0].y) == -35);
  CHECK(from_mid_y(l, d.hits[6].y) == 25);
  // The cursor's column 24 px left of the middle, the words from 16 px left of it.
  CHECK(from_mid_x(l, d.hits[0].x) == -24);
  CHECK(d.hits[0].w == 8 * l.scale * (1 + 4));  // the cursor's cell, a gap of one, "easy"
}

TEST(q2_load_page_keeps_the_autosave_apart_from_58_px_above_the_middle) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "load");
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  CHECK(d.own);
  CHECK(from_mid_y(l, d.hits[0].y) == -58);
  CHECK(d.hits[1].w == 0);  // the gap
  CHECK(from_mid_y(l, d.hits[2].y) == -38);
  CHECK(from_mid_x(l, d.hits[0].x) == -144);
  CHECK(item(m, "load", "save0")->text == "<EMPTY>");
}

TEST(q2_quit_shows_the_quit_picture_and_no_row) {
  Menu m = sm::build_menu(sm::q2_menu());
  const sm::MenuTable& t = sm::q2_menu();
  bool asks = false;
  for (const sm::Entry& e : t.entries)
    if (e.page == "main" && e.id == "quit") asks = e.opens == "quit" && e.line.empty();
  CHECK(asks);
  const Drawn d = draw(m, "quit");
  CHECK(d.own);
  for (const Rect& r : d.hits) CHECK(r.w == 0);
}

TEST(q2_credits_climb_from_the_foot_and_other_pages_are_left_to_the_shared_layout) {
  Menu m = sm::build_menu(sm::q2_menu());
  CHECK(item(m, "single", "credits")->opens == "credits");
  CHECK(!sm::q2_credits().empty() && sm::q2_credits()[0] == "+QUAKE II BY ID SOFTWARE");
  const Drawn d = draw(m, "credits", 1);
  CHECK(d.own);
  CHECK(!d.list.cmds().empty());
  // MULTIPLAYER: the game's three rows, a gap, then the page of the rest.
  const Page& multi = *m.page("multi");
  CHECK(multi.items.size() >= 5 && multi.items[0].id == "join" && multi.items[1].id == "host" &&
        multi.items[2].id == "setup" && multi.items[4].opens == "multimore");
  CHECK(item(m, "multimore", "q2servers") != nullptr);
  CHECK(!draw(m, "input").own);
}

TEST(q2_options_hold_the_games_settings_from_58_px_above_the_middle) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "options");
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  CHECK(d.own);
  const Page& p = *m.page("options");
  CHECK(p.items[0].id == "s_volume" && p.items[4].kind == ItemKind::label);
  CHECK(from_mid_y(l, d.hits[0].y) == -58);
  CHECK(from_mid_y(l, d.hits[5].y) == -8);  // mouse speed after the gap
  // The setting's name ends 8 px left of the middle; the slider runs 16 px right of it.
  CHECK(from_mid_x(l, d.hits[0].x + d.hits[0].w) == 16 + 8 * 12);
  const Item* keys = item(m, "options", "keys");
  CHECK(keys != nullptr && keys->text == "customize controls" && keys->opens == "keys");
  CHECK(item(m, "options", "more")->opens == "moreoptions");
  CHECK(item(m, "moreoptions", "remix") != nullptr);
}

TEST(q2_keys_list_the_games_actions_9_px_apart_and_ours_on_more_keys) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "keys");
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  CHECK(d.own);
  const Page& p = *m.page("keys");
  CHECK(p.items[0].id == "attack" && p.items[22].id == "help");
  CHECK(from_mid_y(l, d.hits[1].y) - from_mid_y(l, d.hits[0].y) == 9);
  CHECK(item(m, "morekeys", "weapprev") != nullptr && item(m, "keys", "weapprev") == nullptr);
}

TEST(q2_player_setup_stands_its_spins_under_titles_and_the_figure_right_of_the_middle) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "setup");
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  CHECK(d.own);
  const Page& p = *m.page("setup");
  size_t model = 0, rate = 0, downloads = 0;
  for (size_t i = 0; i < p.items.size(); i++) {
    if (p.items[i].id == "model") model = i;
    if (p.items[i].id == "rate") rate = i;
    if (p.items[i].id == "downloads") downloads = i;
  }
  CHECK(model > 0 && rate > model && downloads > rate);
  CHECK(from_mid_y(l, d.hits[model].y) == -97 + 70);
  CHECK(from_mid_y(l, d.hits[rate].y) == -97 + 166);
  CHECK(from_mid_y(l, d.hits[downloads].y) == -97 + 186);
  CHECK(from_mid_x(l, d.hits[model].x) == -95 - 48);
  const sm::ClassicPageFrame f{kW, kH, 0, 0, true};
  const Rect fig = sm::q2_classic_pages().figure(art(), f);
  CHECK(from_mid_x(l, fig.x) == 0 && from_mid_y(l, fig.y) == -72 && fig.w == 144 * l.scale);
  // DOWNLOAD OPTIONS opens from here, as in the game, and has the game's own rows under its title.
  CHECK(item(m, "setup", "downloads")->opens == "downloads");
  CHECK(m.page("downloads")->items[0].text == "Download Options");
  CHECK(draw(m, "downloads").own);
}

TEST(q2_start_server_stands_the_games_rows_centred_and_ours_on_the_page_under) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "host");
  CHECK(d.own);
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  const Page& p = *m.page("host");
  const std::vector<std::string_view> want = {"map",       "deathmatch", "timelimit",
                                              "fraglimit", "maxclients", "sv_hostname",
                                              "dmflags",   "start",      "more"};
  CHECK(p.items.size() == want.size() + 1);
  for (size_t i = 0; i < want.size() && i < p.items.size(); i++)
    CHECK_MSG(p.items[i].id == want[i], p.items[i].id);
  CHECK(item(m, "host", "episode") == nullptr && item(m, "host", "teamplay") == nullptr);
  CHECK(item(m, "hostmore", "cl_bots") != nullptr && item(m, "hostmore", "stop") != nullptr);
  // The page centred on its 138 px: the map 69 px above the middle, BEGIN 128 px under it, the
  // boxes 18 px apart from 36 px, the actions' cursor on the middle.
  CHECK(from_mid_y(l, d.hits[0].y) == -69);
  CHECK(from_mid_y(l, d.hits[2].y) == -33 && from_mid_y(l, d.hits[5].y) == 21);
  CHECK(from_mid_y(l, d.hits[7].y) == 59 && from_mid_x(l, d.hits[7].x) == 0);
}

TEST(q2_address_book_types_nine_servers_in_boxes_and_the_rest_on_the_next_page) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Drawn d = draw(m, "addresses");
  CHECK(d.own);
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  const Page& p = *m.page("addresses");
  CHECK(p.items.size() == 11 && p.items[0].kind == ItemKind::text && p.items[9].id == "more");
  CHECK(from_mid_x(l, d.hits[0].x) == -126 && from_mid_y(l, d.hits[0].y) == -62);
  CHECK(from_mid_y(l, d.hits[1].y) == -44);
  CHECK(item(m, "moreaddresses", "adr15") != nullptr && item(m, "addresses", "adr9") == nullptr);
}

TEST(q2_deathmatch_flags_add_the_games_rows_and_show_the_number) {
  Menu m = sm::build_menu(sm::q2_menu());
  const Page& p = *m.page("gameflags");
  CHECK(p.find("teams") != nullptr && p.find("exit") != nullptr);
  CHECK(p.items.size() >= 15 && p.items[14].id == "friendly");
  Page shown = p;
  for (Item& it : shown.items) it.on = false;
  shown.find("teams")->choice = 2;
  // Rows off: the inverted ones (falling, powerups, health, armor, friendly fire) set their bits.
  CHECK(sm::q2_dmflags(shown) == 1 + 2 + 8 + 128 + 256 + 2048);
}

TEST(q2_fill_names_the_map_shows_the_host_name_whole_and_the_skins_icon) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_q2_menu_fill";
  fs::remove_all(dir);
  fs::create_directories(dir / "players" / "male");
  std::ofstream(dir / "maps.lst") << "base1 \"Outer Base\"\nq2dm1 \"The Edge\"\n";
  ge::assets::IndexedImage icon;
  icon.width = icon.height = 32;
  icon.indices.assign(size_t{32} * 32, 255);
  icon.indices[0] = 4;
  icon.palette.assign(768, 0);
  const std::vector<uint8_t> pcx = ge::assets::encode_pcx(icon);
  std::ofstream(dir / "players" / "male" / "grunt_i.pcx", std::ios::binary)
      .write(reinterpret_cast<const char*>(pcx.data()), static_cast<std::streamsize>(pcx.size()));
  ge::vfs::SearchPath files;
  std::string error;
  CHECK_MSG(ge::vfs::add_directory(&files, dir.string(), "baseq2", &error), error);
  ge::console::Console con;
  con.cvars().add({.name = "sv_hostname",
                   .fallback = "Friday night frags",
                   .kind = ge::console::CvarKind::text});
  sm::Host host{.console = &con, .files = &files};
  Page start{.id = "host", .title = "", .items = {}};
  start.items.push_back({.id = "map", .kind = ItemKind::choice, .choices = {"q2dm1"}});
  start.items.push_back({.id = "sv_hostname", .text = "hostname  Frida.."});
  sm::q2_fill(host, start);
  CHECK_MSG(start.find("map")->hint == "The Edge", start.find("map")->hint);
  CHECK_MSG(start.find("sv_hostname")->text == "hostname  Friday night frags",
            start.find("sv_hostname")->text);
  Page setup{.id = "setup", .title = "", .items = {}};
  setup.items.push_back({.id = "model", .kind = ItemKind::choice, .choices = {"male"}});
  setup.items.push_back({.id = "figskin", .kind = ItemKind::choice, .choices = {"grunt"}});
  sm::q2_fill(host, setup);
  const Image* pic = setup.find("figskin")->picture;
  CHECK(pic != nullptr && pic->width == 32);
  if (pic != nullptr) CHECK(pic->rgba[3] == 255 && pic->rgba[7] == 0);  // 255 see-through
  // Start server draws the title on the map's row and the file's name under it.
  Menu m = sm::build_menu(sm::q2_menu());
  m.page("host")->find("map")->hint = "Outer Base";
  const Drawn d = draw(m, "host");
  const sm::ClassicLayout l = sm::classic_screen(art(), kW, kH);
  // The row's pick reaches past the title's end: the name, a gap, the cursor, a gap, the title.
  CHECK(d.hits[0].w == 8 * l.scale * (11 + 3 + 10));
  fs::remove_all(dir);
}
