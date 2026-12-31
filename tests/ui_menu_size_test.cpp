// The size a player wants a menu at: the room a page of a game's own gets for menu_scale and
// menu_fill, in whole pixels or not; the slab view's layout at half size with and without the
// fill; and the settings bound, their words right and their values reaching the menu.
//
// ge:summary Tests menu_scale, menu_fill, menu_padding and menu_align: a page's room, the
// ge:summary layout at half size, the cvars
// ge:keywords test ui menu size scale fill menu_scale menu_fill menu_padding menu_align
// ge:keywords menu_advanced
// ge:keywords menu_space menu_inset
// ge:skill ui testing
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "check.hpp"
#include "console/words.hpp"
#include "ui/menu_options.hpp"
#include "ui/menu_view.hpp"

using namespace ge::ui;

namespace {

bool near(double got, double want, double by) { return std::fabs(got - want) <= by; }

Menu long_menu(int rows) {
  Menu m;
  Page& p = m.add_page("root");
  for (int i = 0; i < rows; i++)
    p.items.push_back({.id = "r" + std::to_string(i), .text = "ROW " + std::to_string(i)});
  m.input({});
  return m;
}

std::ptrdiff_t in_sight(const MenuLayout& l) {
  return std::count_if(l.items.begin(), l.items.end(), [](const Rect& r) { return r.h > 0; });
}

}  // namespace

TEST(at_full_size_a_page_has_its_own_design_centred) {
  for (const bool fill : {false, true}) {
    const MenuSpace s = menu_space(1920, 1080, 640, 480, {.scale = 1, .fill = fill});
    CHECK(near(s.pixels, 2.25, 1e-6));
    CHECK(near(s.width, 640, 1e-3));
    CHECK(near(s.height, 480, 1e-3));
    CHECK(near(s.x, 240, 1));
    CHECK(near(s.y, 0, 1));
  }
}

TEST(a_smaller_page_takes_the_room_it_frees_only_with_fill) {
  const MenuSpace filled =
      menu_space(1280, 960, 640, 480, {.scale = 0.5f, .fill = true, .padding = 0});
  CHECK(near(filled.pixels, 1, 1e-6));
  CHECK(near(filled.width, 1280, 1e-3));
  CHECK(near(filled.height, 960, 1e-3));
  CHECK(filled.x == 0 && filled.y == 0);
  const MenuSpace bare = menu_space(1280, 960, 640, 480, {.scale = 0.5f, .fill = false});
  CHECK(near(bare.width, 640, 1e-3));
  CHECK(near(bare.x, 320, 1e-3));
  CHECK(near(bare.y, 240, 1e-3));
}

TEST(the_padding_comes_off_the_room_a_smaller_menu_frees) {
  // 5 % of 960 is 48 pixels at each edge.
  const MenuSpace half = menu_space(1280, 960, 640, 480, {.scale = 0.5f});
  CHECK(near(half.width, 1280 - 96, 1e-3) && near(half.height, 960 - 96, 1e-3));
  CHECK(half.x == 48 && half.y == 48);
  // At size 1 nothing is freed, and hardly smaller only that little is.
  const MenuSpace one = menu_space(1280, 960, 640, 480, {.padding = 0.25f});
  CHECK(near(one.width, 640, 1e-3) && one.y == 0);
  const MenuSpace most = menu_space(1280, 960, 640, 480, {.scale = 0.95f, .padding = 0.25f});
  CHECK(near(most.width, 640, 0.01) && near(most.height, 480, 0.01));
  // Whole pixels never take the design's own room.
  for (const int h : {480, 720, 1080, 1440}) {
    const MenuSpace s =
        menu_space(h * 4 / 3, h, 320, 200, {.scale = 0.6f, .whole_pixels = true, .padding = 0.25f});
    CHECK(s.width >= 320 && s.height >= 200);
  }
}

TEST(a_smaller_menu_stands_at_the_top_when_asked) {
  const MenuSpace bare =
      menu_space(1280, 960, 640, 480, {.scale = 0.5f, .fill = false, .top = true});
  CHECK(bare.x == 320 && bare.y == 48);
  CHECK(menu_space(1280, 960, 640, 480, {.fill = false, .top = true}).y == 0);

  const Menu m = long_menu(5);
  MenuStyle st;
  const float full = layout_menu(m, 1280, 720, st).column.y;
  st.size.top = true;
  CHECK(layout_menu(m, 1280, 720, st).column.y == full);  // full size: as it was
  for (const bool fill : {false, true}) {
    st.size = {.scale = 0.5f, .fill = fill};
    const MenuLayout middle = layout_menu(m, 1280, 720, st);
    st.size.top = true;
    const MenuLayout top = layout_menu(m, 1280, 720, st);
    CHECK(top.column.y < middle.column.y - 50);
    CHECK(top.column.y >= 36 && top.column.x == middle.column.x);  // under the padding
    CHECK(layout_problems(m, top, st).empty());
  }
}

TEST(pixel_letters_keep_whole_pixels_at_every_size) {
  for (const int h : {480, 720, 1080, 1440, 2160})
    for (const float scale : {0.0f, 0.3f, 0.5f, 0.77f, 1.0f}) {
      const MenuSpace s =
          menu_space(h * 16 / 9, h, 320, 200, {.scale = scale, .fill = true, .whole_pixels = true});
      CHECK(s.pixels >= 1 && s.pixels == static_cast<float>(static_cast<int>(s.pixels)));
      CHECK(s.width >= 320 && s.height >= 200);
      CHECK(s.height * s.pixels <= static_cast<float>(h));
    }
  // A window smaller than the design cannot hold it in whole pixels: it is shrunk to fit.
  const MenuSpace tiny = menu_space(160, 100, 320, 200, {.whole_pixels = true});
  CHECK(near(tiny.pixels, 0.5, 1e-6));
}

TEST(half_size_shows_more_rows_with_fill_and_the_same_page_without) {
  const Menu m = long_menu(40);
  MenuStyle st;
  const MenuLayout one = layout_menu(m, 1920, 1080, st);
  st.size = {.scale = 0.5f, .fill = true};
  const MenuLayout filled = layout_menu(m, 1920, 1080, st);
  st.size.fill = false;
  const MenuLayout bare = layout_menu(m, 1920, 1080, st);
  CHECK(in_sight(one) < 40);
  CHECK(in_sight(filled) > in_sight(one) * 5 / 4);
  CHECK(filled.items[0].h < one.items[0].h);
  CHECK(filled.items[0].w > one.items[0].w * 0.9f);  // the words get the room
  CHECK(bare.safe.x > one.safe.x && bare.safe.bottom() < one.safe.bottom());
  CHECK(bare.items[0].w < one.items[0].w * 0.7f);
  for (const MenuLayout* l : {&filled, &bare}) CHECK(layout_problems(m, *l, st).empty());
}

TEST(a_smaller_menu_shrinks_a_short_page_by_the_size_asked) {
  const Menu m = long_menu(5);
  MenuStyle st;
  const MenuLayout one = layout_menu(m, 1280, 720, st);
  for (const bool fill : {false, true}) {
    st.size = {.scale = 0.5f, .fill = fill};
    const MenuLayout half = layout_menu(m, 1280, 720, st);
    CHECK(near(half.scale, one.scale / 2, 0.01));
    CHECK(near(half.items[0].h, one.items[0].h / 2, 0.5));
    CHECK(near(half.print_scale, one.print_scale / 2, 0.01));
  }
}

TEST(the_menus_settings_are_bound_and_reach_the_menu) {
  ge::console::Cvars cvars;
  MenuOptions o;
  o.bind(cvars);
  for (const char* name :
       {"menu_scale", "menu_fill", "menu_padding", "menu_align", "menu_advanced"}) {
    const ge::console::Cvar* c = cvars.find(name);
    CHECK(c != nullptr);
    if (c) CHECK(ge::console::words_fault(*c) == std::string());
  }
  cvars.set("menu_scale", "0.5", ge::console::Source::local);
  cvars.set("menu_fill", "0", ge::console::Source::local);
  CHECK(near(o.size().scale, 0.5, 1e-6));
  CHECK(!o.size().fill && o.size(true).whole_pixels);
  CHECK(near(o.size().padding, 0.05, 1e-6) && !o.size().top);
  cvars.set("menu_padding", "0.9", ge::console::Source::local);
  cvars.set("menu_align", "1", ge::console::Source::local);
  CHECK(near(o.size().padding, kMostMenuPadding, 1e-6) && o.size().top);
  Menu m = long_menu(1);
  o.apply(m);
  CHECK(!m.show_advanced);
  cvars.set("menu_advanced", "1", ge::console::Source::local);
  o.apply(m);
  CHECK(m.show_advanced);

  // A game that draws its pages at one size has neither size setting.
  ge::console::Cvars fixed;
  MenuOptions p;
  p.bind(fixed, false);
  CHECK(fixed.find("menu_advanced") != nullptr && fixed.find("menu_scale") == nullptr);
}
