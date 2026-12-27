// A GAME'S MENUS AS A MODEL: pages of items, which page is up, which item has the focus, and what
// the player's presses do to them. It holds no pixels (menu_view.hpp lays it out and draws it),
// so a menu is built, driven and tested headless, and a lab or a bot walks it by the same inputs
// a player gives it.
//
// A PAGE is a title and a column of items. An ITEM is one of:
//   - action:  a press that does something the game names by the item's id (PLAY, QUIT), or
//              opens another page (`opens`: OPTIONS);
//   - toggle:  on or off (left, right or a press flips it);
//   - choice:  one of a list (left and right step through it, wrapping; a press steps on);
//   - slider:  a number between `min` and `max` in `step`s (left and right);
//   - text:    words the player types (a name, a server's address): while it has the focus the
//              frame's typed text is added (`entry`, at most `most` bytes), BACKSPACE (`erase`)
//              takes the last character off, each a `changed`; a press is `activated` (the
//              player is done: join that address);
//   - label:   words that are not a stop (a heading, a note); the focus skips them;
//   - back:    returns to the page below (the same as the back press).
// An item may be `disabled` (shown, skipped by the focus) and `prominent` (a bigger slab: the
// one press most players want, PLAY or RESUME), and may carry a `picture` the view shows large
// beside the column while it has the focus (a save slot's, a level's).
//
// INPUT is what the game's input layer (M19's `menu` context) made of this frame's presses, each
// an edge (true on the frame it was pressed): up, down, left, right, accept, back; and the pointer
// (moved, where, clicked) against the item boxes of the last layout. Holding a direction to
// repeat it is the input layer's (its repeat), not the menu's. The text typed this frame (`typed`,
// the platform's text input as UTF-8, M19) and BACKSPACE (`erase`) go to a text item that has the
// focus; a game turns the platform's text input on while one does (`wants_text`).
//
// A PAGE LONGER THAN THE SCREEN is shown a stretch at a time: the layout gives the rows out of
// sight an empty box, and `input` keeps from those boxes which row came first (`shown_from`), so
// the page stands still until the focus leaves the stretch. The pointer never scrolls a page by
// passing over it; a click just past the last row in sight, or just before the first, where the
// view draws its mark, brings the next stretch.
//
// OUTPUT is a list of events the game acts on: an action pressed, a value changed, a page opened
// or closed, and `back` on the root page (the game decides: nothing, a quit prompt, resume).
// The menu never calls the game, so the game's state stays the game's and a menu replays.
//
// THE SOUND A FRAME MAKES (`menu_cue`): the one click a game plays for a frame's presses, by what
// they did: the focus moved, a value changed, a page or an action entered, a page left or the menu
// closed. One a frame, the strongest (`louder`), so a press that opens a page does not also click
// as a move. The menu plays nothing itself: the game maps each cue to its own recording.
//
// ge:summary Menus as a model: pages, items (action toggle choice slider text label back), events
// ge:keywords ui menu main-menu front-door title page item button action toggle choice slider
// ge:keywords label back focus navigation cursor keyboard gamepad pointer mouse event options
// ge:keywords pause settings menu-sound menu-cue click navigate-sound recipe menu_press
// ge:keywords menu_list scripted-presses describe-page text-entry text-field typed erase
// ge:keywords scroll long-page shown_from
// ge:skill ui
// ge:test tests/ui_menu_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "ui/image.hpp"

namespace ge::ui {

enum class ItemKind : uint8_t { action, toggle, choice, slider, text, label, back };

struct Item {
  std::string id{};    // what the game knows it by; unique in its page
  std::string text{};  // what the player reads (from the game's strings table)
  ItemKind kind = ItemKind::action;
  std::string hint{};   // a line about the item, shown while it has the focus
  std::string opens{};  // action: the page it opens, or ""
  bool disabled = false;
  bool prominent = false;
  bool on = false;                     // toggle
  std::vector<std::string> choices{};  // choice
  int choice = 0;
  double value = 0, min = 0, max = 1, step = 0.1;  // slider
  std::string unit{};                              // slider: shown after the value ("%")
  std::string entry{};                             // text: the words typed so far
  size_t most = 64;                                // text: the most bytes it takes
  // A picture shown large beside the column while the item has the focus (a save's, a level's,
  // a replay's); the game owns it and keeps it alive while the item stands.
  const Image* picture = nullptr;

  bool stop() const { return kind != ItemKind::label && !disabled; }
};

struct Page {
  std::string id;
  std::string title;  // "" on the root page, where the game's logo stands instead
  std::vector<Item> items;
  int focus = -1;  // the focused item; -1 before the page is first shown
  // The first row in sight on a page too long for the screen, as last laid out (the header).
  int shown_from = 0;

  Item* find(std::string_view item_id);
  const Item* find(std::string_view item_id) const;
};

struct MenuInput {
  bool up = false, down = false, left = false, right = false;
  bool accept = false, back = false;
  bool del = false;  // the delete key: a page that removes things (a gallery's screenshot) reads it
  bool refresh = false;  // the refresh key (R, F5): a page that lists what it found asks again
  // A letter or number key tapped ('a'..'z', '1'..'9') that a page reads as its own key (a filter).
  char letter = 0;
  std::string typed{};  // the text typed this frame (UTF-8), for a text item with the focus
  int erase = 0;        // BACKSPACEs pressed this frame: as many characters off a text item's end
  bool pointer_moved = false;
  bool click = false;         // the pointer's primary button released over where it was pressed
  bool pointer_held = false;  // the pointer's primary button down (a drag: a figure turned)
  float pointer_x = 0, pointer_y = 0;
};

enum class EventKind : uint8_t { activated, changed, opened, closed, back_at_root };

struct MenuEvent {
  EventKind kind;
  std::string page;  // the page it happened on (opened: the page opened)
  std::string item;  // the item ("" for opened, closed and back_at_root)
};

class Menu {
 public:
  // Pages are added before they are opened; the first page added is the root and is open.
  Page& add_page(std::string id, std::string title = {});
  Page* page(std::string_view id);
  const Page* page(std::string_view id) const;

  // The page up, and the stack of pages under it (root first).
  Page& top();
  const Page& top() const;
  const std::vector<std::string>& stack() const { return stack_; }
  // Every page, in the order added (a game's page filler walks them).
  std::deque<Page>& pages() { return pages_; }
  bool at_root() const { return stack_.size() <= 1; }

  // Opens `id` over the page up (a press on an item that `opens` does this).
  bool open(std::string_view id, std::vector<MenuEvent>* events = nullptr);
  // Closes the page up; false at the root.
  bool close(std::vector<MenuEvent>* events = nullptr);
  // Back to the root, closing every page over it.
  void reset();

  // The focus: moved by `step` stops (wrapping), set directly, or the first stop.
  void move_focus(int step);
  bool focus(std::string_view item_id);
  const Item* focused() const;
  // Whether the item with the focus takes typed text (a game turns its text input on for it).
  bool wants_text() const;

  // One frame's presses. `hit` is the item boxes of the last layout (menu_view.hpp), index for
  // index with the page's items, for the pointer; empty: the pointer is ignored.
  std::vector<MenuEvent> input(const MenuInput& in, const std::vector<Rect>& hit = {});

 private:
  void press(Item& item, std::vector<MenuEvent>& out);
  void adjust(Item& item, int dir, std::vector<MenuEvent>& out);
  void scroll(Page& p, const MenuInput& in, const std::vector<Rect>& hit);
  std::deque<Page> pages_;  // a deque: a page added keeps the others where they are
  std::vector<std::string> stack_;
};

// The sound a frame's presses make (the header), weakest first: a later one wins a frame.
enum class MenuCue : uint8_t { none, move, change, enter, back };
inline MenuCue louder(MenuCue a, MenuCue b) { return a > b ? a : b; }
// The cue of a frame's `events` (opened and activated: enter; changed: change; closed and
// back_at_root: back), else `move` when the focus moved (`moved`), else none.
MenuCue menu_cue(const std::vector<MenuEvent>& events, bool moved);

// The value an item shows on its right: "ON"/"OFF", the choice, the slider's number with its unit,
// the text typed.
std::string item_value(const Item& item, std::string_view on = "ON", std::string_view off = "OFF");

// SCRIPTED PRESSES (a recipe's `menu_press`, docs/console.md § Recipes): a key's name added to one
// frame's input. The names: up, down, left, right, enter (or accept), escape (or back), del,
// refresh, backspace (or erase), or one letter a..z. False for any other word, `in` untouched.
// A recipe types into a text item with `menu_type <text>` (the words as `typed`).
bool menu_key(std::string_view name, MenuInput& in);
// The page up as lines an agent reads (a recipe's `menu_list`): the page's id and title, then one
// line an item: '>' for the focus, '-' for a disabled item, its id, its text, and its value.
std::string describe_page(const Menu& menu);

}  // namespace ge::ui
