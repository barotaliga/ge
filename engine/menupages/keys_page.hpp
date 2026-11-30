// THE KEYS PAGE: a game's actions in a menu page, each row showing the keys bound to it, and the
// player rebinding them by pressing (docs/input.md § Rebinding; the console's binds,
// console/binds.hpp). Any game builds it from its list of actions (the command a bind runs and
// the words the player reads) and drives it from its menu's events and the key the player
// presses next.
//
// - A ROW shows its keys in the binds' order: "---" none, "F" one, "F or MOUSE2" two or more.
// - ACCEPT on a row waits for a key (the row reads "Press a key", `waiting`). The next key binds
//   to the row's command: added beside the keys it has, or, when it has two already, in place of
//   both. A key bound to another command moves here (a key runs one command). ESCAPE while
//   waiting gives up and binds nothing.
// - DEL (or BACKSPACE) on a row unbinds every key of its command.
// Every change goes straight into the binds (the game's `bind` table), so the game's config saves
// it as the player's own (`Binds::changes`).
//
// ge:summary The keys page: actions with their bound keys, rebound by pressing, cleared by DEL
// ge:keywords keys-page controls customize-controls rebind bind press-a-key waiting unbind
// ge:keywords keys_for key_list menupages
// ge:skill ui input console
// ge:test tests/menupages_keys_page_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/binds.hpp"
#include "ui/menu.hpp"

namespace ge::menupages {

struct KeyAction {
  std::string command;  // what the bind runs (`+attack`, `impulse 7`)
  std::string words;    // what the player reads (ATTACK)
};

// The keys bound to `command` in `mode`, in the table's order.
std::vector<std::string> keys_for(const ge::console::Binds& binds, ge::console::BindMode mode,
                                  std::string_view command);
// A row's value: "---" for none, "F", "F or MOUSE2" (the first two, capitals).
std::string key_list(const std::vector<std::string>& keys);

class KeysPage {
 public:
  // The page `id` in `menu` (added the first time), a row an action and a BACK row, each row's
  // value its keys now; the focus kept.
  void fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
            std::span<const KeyAction> actions, const ge::console::Binds& binds,
            ge::console::BindMode mode = ge::console::BindMode::game);
  // A frame's menu events on its page: ACCEPT on a row starts waiting. True when one was its.
  bool event(const ge::ui::MenuEvent& e);
  // The DEL or BACKSPACE press on the focused row of the page up: its keys unbound.
  bool clear(const ge::ui::Menu& menu, ge::console::Binds& binds);
  // The key the player pressed next (a bind's key name) while waiting: bound, or for `escape`
  // nothing. True when the page took it; false while not waiting (the key is the menu's).
  bool key(std::string_view key, ge::console::Binds& binds);

  bool waiting() const { return !waiting_.empty(); }
  // The command the page waits to bind ("" none).
  const std::string& waiting_for() const { return waiting_; }

 private:
  std::string page_;
  std::vector<KeyAction> actions_;
  ge::console::BindMode mode_ = ge::console::BindMode::game;
  std::string waiting_;
};

}  // namespace ge::menupages
