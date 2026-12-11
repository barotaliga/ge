// Quake II's pages in their own places (games/shooters_edge/q2/menu/q2_menu_look.hpp): GAME's rows
// centred down the screen and written from 16 px left of the middle, the gap kept; LOAD's slots
// from 58 px above the middle, the autosave apart; QUIT the quit picture alone with no row to
// point at; CREDITS climbing from the window's foot; a page it does not place left to the shared
// layout; the table's own rows (QUIT asks, MULTIPLAYER's three rows then more...).
//
// ge:summary Tests Quake II's menu pages drawn in their own places
// ge:keywords test q2-menu quake-ii layout rows credits quit classic-pages
// ge:skill ui testing
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"
#include "ui/draw.hpp"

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
  CHECK(!draw(m, "options").own);
}
