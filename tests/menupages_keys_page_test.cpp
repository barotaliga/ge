// engine/menupages/keys_page: a row an action showing its keys, ENTER then a key binds it beside
// the one it has, a third key replaces both, a key bound elsewhere moves, ESCAPE gives up, DEL
// unbinds the row's keys; the menu's own presses drive it.
//
// ge:summary Tests the keys page: rows from the binds, rebinding by pressing, clearing
// ge:keywords test keys-page rebind unbind waiting
// ge:skill ui input testing
#include "check.hpp"
#include "menupages/keys_page.hpp"

namespace mp = ge::menupages;
namespace gc = ge::console;
using namespace ge::ui;

namespace {

const mp::KeyAction kActions[] = {
    {"+attack", "Attack"}, {"+jump", "Jump"}, {"+forward", "Forward"}};

std::string row_value(const Menu& m, std::string_view id) {
  const Item* it = m.page("keys")->find(id);
  return it != nullptr ? item_value(*it) : "<none>";
}

// The menu's presses on the page, each event given to the page.
void press(Menu& m, mp::KeysPage& page, const MenuInput& in) {
  for (const MenuEvent& e : m.input(in)) page.event(e);
}

}  // namespace

TEST(rows_show_each_actions_keys) {
  gc::Binds b;
  b.set(gc::BindMode::game, "mouse1", "+attack");
  b.set(gc::BindMode::game, "space", "+jump");
  b.set(gc::BindMode::game, "mouse2", "+jump");
  Menu m;
  m.add_page("root");
  mp::KeysPage page;
  page.fill(m, "keys", "CONTROLS", kActions, b);
  CHECK_MSG(row_value(m, "key:0") == "MOUSE1", row_value(m, "key:0"));
  CHECK_MSG(row_value(m, "key:1") == "MOUSE2 or SPACE", row_value(m, "key:1"));
  CHECK(row_value(m, "key:2") == "---");
  CHECK(m.page("keys")->items.back().kind == ItemKind::back);
  CHECK(mp::keys_for(b, gc::BindMode::menu, "+jump").empty());
}

TEST(enter_then_a_key_binds_it_and_a_third_replaces_both) {
  gc::Binds b;
  b.set(gc::BindMode::game, "space", "+jump");
  b.set(gc::BindMode::game, "w", "+forward");
  Menu m;
  m.add_page("root");
  mp::KeysPage page;
  page.fill(m, "keys", "CONTROLS", kActions, b);
  m.open("keys");
  CHECK(m.focus("key:1"));
  press(m, page, MenuInput{.accept = true});
  CHECK(page.waiting() && page.waiting_for() == "+jump");
  page.fill(m, "keys", "CONTROLS", kActions, b);
  CHECK(row_value(m, "key:1") == "Press a key");
  CHECK(page.key("mouse2", b));  // beside the one it has
  CHECK(!page.waiting() && b.get(gc::BindMode::game, "mouse2") == "+jump");
  CHECK(b.get(gc::BindMode::game, "space") == "+jump");
  press(m, page, MenuInput{.accept = true});
  CHECK(page.key("w", b));  // a third: both replaced; w moves from +forward
  CHECK(mp::keys_for(b, gc::BindMode::game, "+jump") == std::vector<std::string>{"w"});
  CHECK(mp::keys_for(b, gc::BindMode::game, "+forward").empty());
  press(m, page, MenuInput{.accept = true});
  CHECK(page.key("escape", b) && !page.waiting());  // given up: nothing bound
  CHECK(mp::keys_for(b, gc::BindMode::game, "+jump") == std::vector<std::string>{"w"});
  CHECK(!page.key("x", b));  // not waiting: the key is the menu's
}

TEST(del_unbinds_the_focused_rows_keys) {
  gc::Binds b;
  b.set(gc::BindMode::game, "mouse1", "+attack");
  b.set(gc::BindMode::game, "ctrl", "+attack");
  b.set(gc::BindMode::game, "space", "+jump");
  Menu m;
  m.add_page("root");
  mp::KeysPage page;
  page.fill(m, "keys", "CONTROLS", kActions, b);
  CHECK(!page.clear(m, b));  // not up
  m.open("keys");
  CHECK(m.focus("key:0"));
  CHECK(page.clear(m, b));
  CHECK(mp::keys_for(b, gc::BindMode::game, "+attack").empty());
  CHECK(b.get(gc::BindMode::game, "space") == "+jump");
  page.fill(m, "keys", "CONTROLS", kActions, b);
  CHECK(row_value(m, "key:0") == "---");
}
