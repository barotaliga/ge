// games/shooters_edge/client/hud/hub_board.hpp: what the games' scoreboards for the hub share. A
// drawn list comes back as lines of text, fills and named pictures; a sheet is cut to what stands
// on it; minutes are known only where a record tells anyone's.
//
// ge:summary Test: a drawn list read back as a hub board's items, the sheet cut, minutes told
// ge:keywords test hub scoreboard board-sheet sheet_of_list cut_sheet says_minutes
// ge:skill net ui testing
#include "shooters_edge/client/hud/hub_board.hpp"

#include "check.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_view.hpp"

namespace cl = shooters_edge::client;
namespace menu = shooters_edge::menu;
using Kind = ge::hub::BoardItem::Kind;

TEST(cells_a_letter_apart_come_back_as_one_line_of_the_bytes_they_are) {
  menu::ClassicArt art;
  art.glyphs.width = art.glyphs.height = 128;
  ge::ui::Image picture, stranger;
  picture.width = picture.height = 16;
  ge::ui::DrawList list;
  list.begin(320, 200);
  const menu::ClassicLayout l;
  const menu::ClassicPen pen{list, art, l};
  pen.text("one two", 10, 20, false);
  pen.text("far", 100, 20, false);
  pen.text("low", 10, 30, true);
  list.rect({5, 6, 7, 8}, ge::ui::hex(0x336699));
  for (const ge::ui::Image* i : {&picture, &stranger}) {
    ge::ui::Box b;
    b.rect = {1, 2, 16, 16};
    b.image = i;
    list.box(b);
  }
  ge::hub::BoardSheet out;
  cl::sheet_of_list(list, art.glyphs, {{&picture, "banner"}}, out);
  CHECK(out.items.size() == 5);
  if (out.items.size() != 5) return;
  CHECK(out.items[0].text == "one two" && out.items[0].x == 10 && out.items[0].y == 20);
  CHECK(out.items[0].kind == Kind::letters && out.items[0].w == 8 && out.items[0].h == 8);
  CHECK(out.items[1].text == "far" && out.items[1].x == 100);
  CHECK(out.items[2].text == "\xec\xef\xf7");  // the sheet's second half: each byte plus 128
  CHECK(out.items[3].kind == Kind::fill && out.items[3].rgb == 0x336699);
  CHECK(out.items[3].x == 5 && out.items[3].h == 8);
  CHECK(out.items[4].kind == Kind::picture && out.items[4].text == "banner");
}

TEST(a_sheet_is_cut_to_what_stands_on_it) {
  ge::hub::BoardSheet s;
  ge::hub::BoardItem line, fill;
  line.x = 40, line.y = 50, line.text = "ten";
  fill.kind = Kind::fill;
  fill.x = 60, fill.y = 70, fill.w = 30, fill.h = 5;
  s.items = {line, fill};
  cl::cut_sheet(s, 4);
  CHECK(s.width == 58 && s.height == 33);  // 40..90 and 50..75, four round them
  CHECK(s.items[0].x == 4 && s.items[0].y == 4 && s.items[1].x == 24 && s.items[1].y == 24);
  cl::cut_sheet(s, 4, 100);  // no narrower than the screen: what stands on it goes to the middle
  CHECK(s.width == 100 && s.height == 33 && s.items[0].x == 25 && s.items[1].x == 45);
}

TEST(minutes_are_known_where_anyone_s_are_told) {
  ge::net::Status s;
  s.players.resize(2);
  CHECK(!cl::says_minutes(s));
  s.players[1].minutes = 3;
  CHECK(cl::says_minutes(s));
}
