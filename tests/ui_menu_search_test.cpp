// Searching a menu and what a result opens: the pages a player can reach, the words that find a
// row, their order, and `show_row`; then the simple and the advanced rows it works across: what is
// hidden, what the focus passes, what a page says it hides.
//
// ge:summary Tests menu search, opening a result, and the simple and advanced rows of a page
// ge:keywords test ui menu search search_menu show_row simple advanced hidden_changed dimmed why
// ge:skill ui testing
#include "ui/menu_search.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "ui/menu_view.hpp"

using namespace ge::ui;

namespace {

Menu settings() {
  Menu m;
  m.add_page("root").items = {{.id = "play", .text = "Play"},
                              {.id = "video", .text = "Video", .opens = "video"},
                              {.id = "find", .text = "Search", .opens = "find"}};
  m.add_page("video", "Video").items = {
      {.id = "quality", .text = "Quality", .kind = ItemKind::choice, .choices = {"Low", "High"}},
      {.id = "aa",
       .text = "Anti-Aliasing",
       .kind = ItemKind::choice,
       .words = "r_msaa",
       .choices = {"Off", "4x MSAA"}},
      {.id = "h-expert", .text = "Expert", .kind = ItemKind::label},
      {.id = "detail",
       .text = "Texture Detail",
       .kind = ItemKind::slider,
       .advanced = true,
       .changed = true,
       .words = "r_picmip"},
      {.id = "gamma", .text = "Brightness", .kind = ItemKind::slider, .words = "r_gamma gamma"},
      {.id = "tab:sound", .text = "Sound"},
      {.id = "back", .text = "Back", .kind = ItemKind::back}};
  m.add_page("sound", "Sound").items = {
      {.id = "vol", .text = "Volume", .kind = ItemKind::slider, .hint = "How loud all of it is"},
      {.id = "quiet",
       .text = "Texture of Silence",
       .disabled = true,
       .why = "Server",
       .advanced = true}};
  Page& find = m.add_page("find", "Search");
  find.searched = false;
  find.items = {{.id = "text", .text = "Volume", .kind = ItemKind::text}};
  m.add_page("lost", "Lost").items = {{.id = "x", .text = "Volume"}};
  m.input({});
  return m;
}

std::string first(const Menu& m, std::string_view text) {
  const std::vector<MenuHit> hits = search_menu(m, text);
  return hits.empty() ? "" : hits.front().page + "/" + hits.front().item;
}

}  // namespace

TEST(a_row_is_found_by_its_name_its_setting_and_its_values) {
  const Menu m = settings();
  CHECK(first(m, "bright") == "video/gamma");
  CHECK(first(m, "gamma") == "video/gamma");
  CHECK(first(m, "PICMIP") == "video/detail");  // advanced, and by the setting's middle
  CHECK(first(m, "r_picmip") == "video/detail");
  CHECK(first(m, "antialias") == "video/aa");
  CHECK(first(m, "anti-ali") == "video/aa");
  CHECK(first(m, "loud") == "sound/vol");
  CHECK(first(m, "video low") == "video/quality");  // every word, wherever it stands
  CHECK(first(m, "bright picmip") == "");
  CHECK(first(m, "ow") == "");  // two letters find the start of a word only
  CHECK(search_menu(m, "").empty() && search_menu(m, " - ").empty());
}

TEST(only_pages_a_player_can_reach_are_searched_and_the_way_is_said) {
  const Menu m = settings();
  const std::vector<MenuHit> hits = search_menu(m, "volume");
  CHECK(hits.size() == size_t{1});  // not the search page itself, nor the page nothing opens
  if (!hits.empty()) CHECK(hits[0].path == "Video > Sound");
  CHECK(search_menu(m, "texture", 1).size() == size_t{1});
}

TEST(the_best_match_is_first_and_equals_keep_the_menus_order) {
  const Menu m = settings();
  const std::vector<MenuHit> hits = search_menu(m, "texture");
  CHECK(hits.size() == size_t{2});
  if (hits.size() == 2) CHECK(hits[0].item == "detail" && hits[1].item == "quiet");
  CHECK(first(m, "video") == "root/video");  // the page itself before the rows on it
}

TEST(a_result_opens_its_page_on_the_row_even_an_advanced_one) {
  Menu m = settings();
  m.show_advanced = false;
  m.open("find");
  std::vector<MenuEvent> ev;
  CHECK(m.show_row("video", "detail", &ev));
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::opened);
  CHECK(m.top().id == "video" && m.focused() && m.focused()->id == "detail");
  CHECK(m.hidden_changed(m.top()) == 0);
  // Left and entered again, the page is simple once more.
  m.close();
  CHECK(m.top().id == "find");
  m.open("video");
  CHECK(m.hidden_changed(m.top()) == 1);
  // A page already open under the one up is gone back to.
  m.open("find");
  ev.clear();
  CHECK(m.show_row("video", "gamma", &ev));
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::closed && m.stack().size() == 3);
  CHECK(!m.show_row("video", "nothing") && !m.show_row("nowhere", "gamma"));
}

TEST(a_simple_page_hides_advanced_rows_and_the_focus_passes_them) {
  Menu m = settings();
  m.open("video");
  const Page& p = m.top();
  for (size_t i = 0; i < p.items.size(); i++) CHECK(m.shown(p, i));
  m.show_advanced = false;
  CHECK(m.shown(p, 2) && !m.shown(p, 3) && m.shown(p, 4));  // the heading keeps its other row
  m.focus("aa");
  m.move_focus(1);
  CHECK(m.focused()->id == "gamma");
  CHECK(!m.focus("detail"));
  const MenuLayout l = layout_menu(m, 1280, 720, {});
  CHECK(l.items.size() == p.items.size() && l.items[3].h == 0 && l.items[4].h > 0);
  CHECK(l.items[4].y > l.items[2].bottom() - 0.5f && layout_problems(m, l, {}).empty());
  CHECK(describe_page(m).find("Texture Detail") == std::string::npos);
  CHECK(describe_page(m).find("(1 changed and hidden: advanced)") != std::string::npos);
  // A heading whose every row is hidden goes with them.
  m.page("video")->items[4].advanced = true;
  m.page("video")->items[5].advanced = true;
  m.page("video")->items[6].advanced = true;
  CHECK(!m.shown(p, 2));
}

TEST(a_long_simple_page_scrolls_over_its_hidden_rows) {
  Menu m;
  Page& p = m.add_page("root");
  for (int i = 0; i < 90; i++)
    p.items.push_back({.id = std::to_string(i), .text = "ROW", .advanced = i % 3 != 0});
  m.show_advanced = false;
  m.input({});
  for (int k = 0; k < 30; k++) {
    const MenuLayout l = layout_menu(m, 1280, 720, {});
    CHECK(m.focused()->id == std::to_string(k * 3));
    CHECK(l.items[static_cast<size_t>(k) * 3].h > 0 && layout_problems(m, l, {}).empty());
    MenuInput down;
    down.down = true;
    m.input(down, l.items);
  }
  // At the end only hidden rows are left: no mark, and a click past the last row stays.
  m.focus("87");
  MenuLayout l = layout_menu(m, 1280, 720, {});
  CHECK(l.more_below.h == 0 && l.more_above.h > 0);
  MenuInput click;
  click.click = true;
  click.pointer_x = l.items[87].x + 5, click.pointer_y = l.items[87].bottom() + 5;
  m.input(click, l.items);
  CHECK(m.focused()->id == "87");
}

TEST(a_dimmed_row_shows_why_where_its_value_was) {
  Item it{.id = "a", .text = "Bloom", .kind = ItemKind::toggle, .disabled = true, .why = "Classic"};
  CHECK(item_value(it) == "Classic");
  it.disabled = false;
  CHECK(item_value(it) == "OFF");
}
