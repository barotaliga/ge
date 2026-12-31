// engine/serverlist/browser_input.cpp: letters as keys and as words, the search line, a server's
// match and its players, the filters as a list, and the engine's look over each.
//
// ge:summary Tests the server browser's views and keys: search line, preview, filters, letters
// ge:keywords test server-browser browser-view search-line preview filters-panel letters
// ge:skill net testing
#include <algorithm>

#include "serverlist_net.hpp"

using namespace browser_net;
using serverlist::BrowserResult;
using serverlist::BrowserView;

namespace {

struct Seated {
  Net net;
  console::Console con;
  ServerBrowser page;
  Seated() {
    page.attach(con);
    net.host("alpha|dm2|1|zed");
    net.host("beta|dm3|0");
    net.host("gamma|dm3|2|anna,bo");
    page.open(net.game(page));
    net.run(page, 1.5);
  }
  BrowserResult type(const char* words) {
    BrowserInput in;
    in.typed = words;
    return page.input(in);
  }
  BrowserResult press(bool BrowserInput::*key) {
    BrowserInput in;
    in.*key = true;
    return page.input(in);
  }
  void draw(int wide = 1280, int high = 720) {
    ui::DrawList out;
    out.begin(wide, high);
    page.draw(out, ui::MenuStyle{});
    CHECK(page.problems().empty());
  }
  std::string cvar(const char* name) { return con.cvars().find(name)->value; }
};

}  // namespace

TEST(letters_are_words_on_the_search_line_and_keys_elsewhere) {
  Seated s;
  s.type("f");
  CHECK(s.page.searching() && s.page.search().empty());
  s.type("be");
  s.type("t");
  CHECK(s.page.search() == "bet" && (names(s.page) == Names{"beta"}));
  s.press(&BrowserInput::erase);
  CHECK(s.page.search() == "be");
  s.type(" w");  // a space and a W are letters here
  CHECK(s.page.view() == BrowserView::list && s.page.search() == "be w");
  CHECK(s.press(&BrowserInput::back) == BrowserResult::none);  // the words go first
  CHECK(s.page.search().empty() && !s.page.searching());
  CHECK(s.press(&BrowserInput::back) == BrowserResult::leave);

  s.type("/");
  s.type("dm3");
  CHECK(s.press(&BrowserInput::join) == BrowserResult::none);  // back to the list
  CHECK(!s.page.searching() && s.page.rows().size() == 2);
  s.type("l");
  CHECK(s.page.is_favourite(s.page.rows()[0]) && s.page.search() == "dm3");
  CHECK(s.press(&BrowserInput::join) == BrowserResult::join);
}

TEST(up_from_the_first_row_goes_to_a_search_line_that_is_drawn) {
  Seated s;
  const auto searching_after = [&s](bool BrowserInput::*key) {
    s.press(key);
    return s.page.searching();
  };
  CHECK(!searching_after(&BrowserInput::up));  // no look has drawn one
  s.draw();
  for (bool BrowserInput::*key : {&BrowserInput::down, &BrowserInput::up})
    CHECK(!searching_after(key));
  CHECK(s.page.selected() == 0 && searching_after(&BrowserInput::up));
  CHECK(!searching_after(&BrowserInput::down) && s.page.selected() == 0);
}

TEST(k_keeps_the_words_under_a_number_and_frees_it) {
  Seated s;
  s.page.set_search("map:dm3");
  s.type("k");
  CHECK(s.cvar("sb_filter3") == "MAP:DM3=map:dm3");
  CHECK(!s.page.note().empty());
  s.page.input({});
  CHECK(!s.page.note().empty());  // until the next key
  s.press(&BrowserInput::down);
  CHECK(s.page.note().empty());
  s.page.set_search("");
  s.type("3");
  CHECK(s.page.rows().size() == 2 && s.page.saved_filters()[2].on);
  s.type("3");
  s.page.set_search("map:dm3");
  s.type("k");
  CHECK(s.cvar("sb_filter3").empty());
}

TEST(space_opens_a_servers_match_and_its_players) {
  Seated s;
  s.page.set_search("gamma");
  s.type(" ");
  CHECK(s.page.view() == BrowserView::preview);
  s.draw();
  CHECK((s.page.preview_order() == std::vector<int>{0, 1}) && s.page.preview_player() == 0);
  s.press(&BrowserInput::right);
  s.press(&BrowserInput::right);
  CHECK(s.page.preview_player() == 1);
  s.type("n");
  CHECK(s.page.is_friend("bo") && s.cvar("sb_maxping") == "0");
  s.page.set_search("");
  const int was = s.page.selected();
  s.press(s.page.selected() == 0 ? &BrowserInput::down : &BrowserInput::up);
  CHECK(s.page.view() == BrowserView::preview && s.page.selected() != was);
  s.draw();
  s.press(&BrowserInput::back);
  CHECK(s.page.view() == BrowserView::list);
  s.type(" ");
  CHECK(s.press(&BrowserInput::join) == BrowserResult::join);
}

TEST(tab_lists_the_filters_to_step) {
  Seated s;
  s.press(&BrowserInput::panel);
  CHECK(s.page.view() == BrowserView::filters);
  s.draw();
  const auto rows = s.page.filter_rows();
  int empty = 0;
  while (rows[static_cast<size_t>(empty)].name != "EMPTY SERVERS") empty++;
  for (int i = 0; i < empty; i++) s.press(&BrowserInput::down);
  CHECK(s.page.filter_selected() == empty);
  s.press(&BrowserInput::right);
  CHECK(s.cvar("sb_hideempty") == "1");
  s.press(&BrowserInput::left);
  CHECK(s.cvar("sb_hideempty") == "0");
  BrowserInput click;
  click.click = true;
  // Down the panel at the right: a click on a row steps it.
  click.pointer = {1100, 0};
  for (float y = 60; y < 400 && s.page.filter_rows()[0].on == rows[0].on; y += 8) {
    click.pointer.y = y;
    s.page.input(click);
  }
  CHECK(s.page.filter_rows()[0].on != rows[0].on);
  CHECK(s.press(&BrowserInput::back) == BrowserResult::none);
  CHECK(s.page.view() == BrowserView::list);
}

TEST(every_view_fits_a_small_and_an_upright_screen) {
  Seated s;
  for (const auto& [wide, high] : {std::pair{640, 480}, {1920, 1080}, {720, 1280}}) {
    s.draw(wide, high);
    s.type(" ");
    s.draw(wide, high);
    s.press(&BrowserInput::back);
    s.press(&BrowserInput::panel);
    s.draw(wide, high);
    s.press(&BrowserInput::back);
  }
}

TEST(the_players_go_by_rows_where_the_game_says_and_the_keys_told_follow) {
  Net net;
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  net.host("alpha|dm2|1|zed");
  net.host("gamma|dm3|2|anna,bo");
  serverlist::BrowserGame game = net.game(page);
  game.players_by_rows = true;
  page.open(game);
  net.run(page, 1.5);
  const auto tells = [&](const char* words) {
    const std::vector<std::string> told = page.keys();
    return std::find(told.begin(), told.end(), words) != told.end();
  };
  CHECK(!tells("K KEEP") && !tells("Q WAIT"));
  while (page.preview_order().size() != 2) {
    BrowserInput down;
    down.down = true;
    page.input(down);
  }
  BrowserInput in;
  in.typed = " ";
  page.input(in);
  CHECK(tells("UP/DOWN PLAYER") && tells("LEFT/RIGHT SERVER") && tells("SPACE BACK"));
  const int first = page.preview_player();
  BrowserInput down;
  down.down = true;
  page.input(down);
  CHECK(page.preview_player() != first);
  BrowserInput side;
  side.left = side.right = false;
  (page.selected() == 0 ? side.right : side.left) = true;
  page.input(side);
  CHECK(page.preview_order().size() == 1);
}

TEST(a_games_own_keys_stand_in_for_the_pages) {
  Net net;
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  net.host("alpha|dm2|1|zed");
  net.host("beta|dm3|0");
  serverlist::BrowserGame game = net.game(page);
  game.keys = {{serverlist::Press::quick, "T"}, {serverlist::Press::panel, "SHIFT+F"}};
  page.open(game);
  net.run(page, 1.5);
  const std::vector<std::string> told = page.keys();
  CHECK(std::find(told.begin(), told.end(), "T QUICK JOIN") != told.end());
  CHECK(std::find(told.begin(), told.end(), "SHIFT+F FILTERS") != told.end());
  BrowserInput in;
  in.typed = "j";
  CHECK(page.input(in) == BrowserResult::none && page.note().empty());  // the page's own is free
  in.typed = "o";
  const std::string was = con.cvars().find("sb_sortservers")->value;
  page.input(in);
  CHECK(con.cvars().find("sb_sortservers")->value != was);
  in.typed = "t";
  CHECK(page.input(in) == BrowserResult::join);
}
