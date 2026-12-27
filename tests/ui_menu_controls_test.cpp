// engine/ui/menu_controls.hpp: the tab pages and row ids, the keys a move counts (its command, the
// game's older spellings, synonyms), the label, binding, a third key, clearing and greying.
//
// ge:summary Tests the controls page: tabs, row ids, keys by spelling, label, bind, clear, grey
// ge:keywords test ui menu controls keys binds bind unbind moves tabs keys_label
// ge:skill ui testing
#include "ui/menu_controls.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/binds.hpp"

using namespace ge::ui;
namespace console = ge::console;

namespace {

std::vector<Move> moves() {
  return {{"+attack", "attack", "Move"},
          {"+forward", "walk forward", "Move"},
          {"weapnext", "next weapon", "Weapons", {"impulse 10"}},
          {"+zoom", "zoom", "Weapons"}};
}

console::Console& with_commands(console::Console& con) {
  con.add_command("+attack", "", [](auto&&...) {});
  con.add_command("+forward", "", [](auto&&...) {});
  con.add_command("weapnext", "", [](auto&&...) {});
  return con;
}

}  // namespace

TEST(keys_are_labelled_to_twelve_characters) {
  CHECK(keys_label({}) == "---");
  CHECK(keys_label({"mouse1"}) == "MOUSE1");
  CHECK(keys_label({"mwheelup", "mwheeldown"}) == "WHEEL UP");  // 18 would not fit
  CHECK(keys_label({"a", "b", "c", "d", "e"}) == "A, B, C, D");
  CHECK(keys_label({"ctrl", "f"}) == "CTRL, F");
}

TEST(tabs_make_pages_and_rows_count_through_the_list) {
  Menu m;
  m.add_page("root");
  ControlsPage page(m, "keys", moves());
  CHECK(page.pages() == (std::vector<std::string>{"keys", "keys_weapons"}));
  const Page& first = *m.page("keys");
  CHECK(first.items[0].id == "tab:keys" && first.items[1].id == "tab:keys_weapons");
  CHECK(first.items[1].text == "Weapons");
  CHECK(first.items[2].id == "c0" && first.items[3].id == "c1");
  CHECK(m.page("keys_weapons")->items[2].id == "c2");
  CHECK(page.move_of("c3") == std::optional<size_t>(3));
  CHECK(!page.move_of("c4") && !page.move_of("c") && !page.move_of("c1x") && !page.move_of("x1"));
}

TEST(a_list_without_tabs_is_one_page) {
  Menu m;
  m.add_page("root");
  ControlsPage page(m, "keys", {{"+jump", "jump"}, {"+back", "back"}});
  CHECK(page.pages() == (std::vector<std::string>{"keys"}));
  CHECK(m.page("keys")->items.size() == 2);
}

TEST(keys_count_by_every_spelling_in_bind_order) {
  console::Console con(false);
  with_commands(con);
  con.add_command_synonym("nextweap", "weapnext");
  Menu m;
  m.add_page("root");
  ControlsPage page(m, "keys", moves());
  auto& b = con.binds();
  b.set(console::BindMode::game, "z", "WEAPNEXT");
  b.set(console::BindMode::game, "mwheelup", "impulse 10");
  b.set(console::BindMode::game, "x", "nextweap");
  b.set(console::BindMode::menu, "y", "weapnext");  // another mode: not counted
  const std::vector<std::string> keys = page.keys_of(2, con);
  std::vector<std::string> sorted = keys;
  std::sort(sorted.begin(), sorted.end());
  CHECK(sorted == (std::vector<std::string>{"mwheelup", "x", "z"}));
  CHECK(keys == sorted);  // the table's own order
}

TEST(binding_a_third_key_replaces_the_two) {
  console::Console con(false);
  with_commands(con);
  Menu m;
  m.add_page("root");
  ControlsPage page(m, "keys", moves());
  CHECK(!page.bind(0, "nosuchkey", con));
  CHECK(page.bind(0, "mouse1", con));
  CHECK(page.bind(0, "CTRL", con));
  CHECK(page.keys_of(0, con) == (std::vector<std::string>{"ctrl", "mouse1"}));
  CHECK(page.bind(0, "f", con));
  CHECK(page.keys_of(0, con) == (std::vector<std::string>{"f"}));
  page.clear(0, con);
  CHECK(page.keys_of(0, con).empty());
}

TEST(a_moves_keys_are_found_bound_and_cleared_without_a_page) {
  console::Console con(false);
  with_commands(con);
  const Move move{.command = "impulse 10", .words = "NEXT WEAPON"};
  CHECK(!bind_key(move, "nosuchkey", con));
  CHECK(bind_key(move, "MWHEELUP", con) && bind_key(move, "x", con));
  CHECK(keys_of(move, con) == (std::vector<std::string>{"mwheelup", "x"}));
  CHECK(bind_key(move, "z", con));
  CHECK(keys_of(move, con) == (std::vector<std::string>{"z"}));
  clear_keys(move, con);
  CHECK(keys_of(move, con).empty());
}

TEST(rows_grey_without_their_command_and_show_their_keys) {
  console::Console con(false);
  with_commands(con);
  con.binds().set(console::BindMode::game, "mouse1", "+attack");
  Menu m;
  m.add_page("root");
  ControlsPage page(m, "keys", moves());
  page.refresh(&con);
  CHECK(m.page("keys")->find("c0")->choices[0] == "MOUSE1");
  CHECK(!m.page("keys")->find("c0")->disabled);
  CHECK(m.page("keys_weapons")->find("c3")->disabled);  // +zoom is unknown
  page.refresh(nullptr);
  CHECK(m.page("keys")->find("c0")->disabled);
  CHECK(m.page("keys")->find("c0")->choices[0] == "---");
}

TEST(a_changed_row_waits_for_a_key_and_tabs_swap) {
  Menu m;
  m.add_page("root");
  ControlsPage page(m, "keys", moves());
  m.open("keys");
  CHECK(page.handle({{EventKind::changed, "keys", "c1"}}) == std::optional<size_t>(1));
  CHECK(!page.handle({{EventKind::activated, "keys", "tab:keys_weapons"}}));
  CHECK(m.top().id == "keys_weapons");
  CHECK(m.stack().size() == 2);
}
