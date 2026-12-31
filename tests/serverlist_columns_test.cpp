// engine/serverlist/browser_columns.cpp: the sb_show settings' columns, a player's own order, and
// arranging them on the page.
//
// ge:summary Tests the server list's columns: defaults, the setting, moving and hiding on the page
// ge:keywords test server-browser sb_columns arrange-columns hidden-column
// ge:skill net testing
#include "serverlist_net.hpp"

using namespace browser_net;
using serverlist::BrowserView;

namespace {

struct Seated {
  Net net;
  console::Console con;
  ServerBrowser page;
  Seated() {
    page.attach(con);
    net.host("alpha|dm2|1|zed");
    page.open(net.game(page));
    net.run(page, 1.5);
  }
  void type(const char* words) {
    BrowserInput in;
    in.typed = words;
    page.input(in);
  }
  void press(bool BrowserInput::*key, int times = 1) {
    BrowserInput in;
    in.*key = true;
    for (int i = 0; i < times; i++) page.input(in);
  }
  std::string cvar() { return con.cvars().find("sb_columns")->value; }
};

}  // namespace

TEST(the_columns_are_moved_and_hidden_on_the_page) {
  Seated s;
  CHECK(s.cvar().empty());
  s.type("c");
  CHECK(s.page.view() == BrowserView::columns);
  s.press(&BrowserInput::down);  // the map
  s.press(&BrowserInput::left);  // before the name
  CHECK(s.cvar() == "map name mode players bots ping");
  s.press(&BrowserInput::join);
  CHECK(s.cvar() == "name mode players bots ping");
  s.press(&BrowserInput::join);
  CHECK(s.cvar() == "map name mode players bots ping");  // back where it stood
  s.type("w");                                           // no other key works here
  CHECK(s.page.view() == BrowserView::columns && s.page.note().empty());
  s.type("c");
  CHECK(s.page.view() == BrowserView::list);
}

TEST(one_column_always_stays) {
  Seated s;
  s.con.cvars().set("sb_columns", "ping", console::Source::local);
  s.type("c");
  s.press(&BrowserInput::join);
  CHECK(s.cvar() == "ping" && !s.page.note().empty());
}

TEST(a_click_picks_a_column_and_the_next_hides_it) {
  Seated s;
  s.type("c");
  ui::DrawList out;
  out.begin(1280, 720);
  s.page.draw(out, ui::MenuStyle{});
  CHECK(s.page.problems().empty());
  BrowserInput click;
  click.click = true;
  // Down the panel at the right, until a second press on a row hides its column.
  for (float y = 100; y < 700 && s.cvar().empty(); y += 10) {
    click.pointer = {1100, y};
    s.page.input(click);
  }
  CHECK(!s.cvar().empty());
}
