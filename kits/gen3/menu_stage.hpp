// A GAME'S MENUS RUNNING: the menus of a `MenuSet` opened and closed, the pointer and the keys
// taken to the item they are for, the language's own script words performed, and the fades and
// moves they start carried on over time. The stage changes the menus it was given (what shows,
// colours, rectangles) and keeps the rest itself: focus, lists' rows, the text being typed. `draw`
// lays out what is open (menu_draw.hpp). No GPU and no clock: `MenuFrame::time_ms` is the time.
//
// - **Open and close**: a menu opened shows, takes the focus from every other, runs its opening
//   script and starts its sound loop; films begin again (`films` counts it). A `modal` one opens
//   the menu that had the focus again when it closes. Closing runs the closing script of a menu
//   that showed.
// - **Focus** is each menu's own, and stays on an item when the pointer leaves it. A plain text
//   takes it only with the pointer on its words. The first item under the pointer that can take it
//   does; the item before or after by a key takes it wherever the pointer is.
// - **Scripts** are words with their values, `;` between them. `show`, `hide`, the fades,
//   `setitemcolor`, `transition` and `orbit` act on every item whose name or group is the one
//   given, whatever its case; with `star_names`, `page*` is every one that begins so, case and all.
//   A word that is not the language's goes to `MenuHost::word`; one nobody knows is skipped to the
//   next `;`.
// - **Fades** go by the menu's step, one at most each `advance`: the opacity of a fill with a
//   picture, else of the item's text or of what the game draws there. An item with none of the
//   three does not fade: it stays as it is.
// - **Moves** go in a straight line, a share of the way each step; an orbit turns 3 degrees a step.
// - **A list** scrolls by its bar (arrows repeat while held, faster and faster; the thumb follows
//   the pointer) and by keys while the pointer is on it. A click chooses the row under it, none
//   below the last; a second within 0.3 s runs its double-click script.
//
// A script may not read the menus again (`MenuSet::menus` moving under it): a game's word that
// does so waits until the call that ran it is back.
//
// ge:summary A gen3 game's menus run: open and close, focus, keys, pointer, scripts, fades, lists
// ge:keywords menu-stage menustage menuhost menurules menu-script menuargs onopen onclose
// ge:keywords fadein transition orbit setfocus execkey uiscript feeder doubleclick modal
// ge:keywords edit-field bind-key pointer-move outofboundsclick
// ge:skill gen3 ui
// ge:test tests/gen3_menu_stage_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_file.hpp"

namespace ge::gen3 {

// A script being performed: what follows the word just read. A read past the word's end (`;` or
// the script's) is false.
class MenuArgs {
 public:
  explicit MenuArgs(const MenuScript& script) : script_(script) {}
  bool text(std::string& out);
  bool number(float& out);
  bool whole(int32_t& out);
  bool rect(MenuRect& out);
  bool colour(MenuColour& out);
  // The next word of the script, past any `;`.
  bool word(std::string& out);
  void skip();  // to the next `;`

 private:
  const MenuScript& script_;
  size_t at_ = 0;
};

// Where a script runs: a menu, and the item it belongs to (-1: the menu's own).
struct MenuSpot {
  size_t menu = 0;
  int32_t item = -1;
};

// What a menu asks of the game; one left empty does nothing. Settings are read by `MenuFrame`.
struct MenuHost {
  std::function<void(std::string_view name, const std::string& value)> set;
  std::function<void(const std::string& command)> command;
  std::function<void(const std::string& sound)> play;
  std::function<void(const std::string& track)> loop;
  // A script's word that is not the language's: false when the game has none such.
  std::function<bool(const std::string& word, MenuArgs& args, MenuSpot from)> word;
  std::function<void(float feeder, int32_t row)> chosen;  // a list's row
  // A key on an item the game draws: true when it took it (the item's action then runs).
  std::function<bool(const MenuItem& item, int32_t key)> owner_key;
  // `key` now runs `command`; -1: no key does.
  std::function<void(const std::string& command, int32_t key)> bind;
  // Whether a letter may be typed into the item's text; empty: any.
  std::function<bool(const MenuItem& item, char letter)> letter;
  std::function<void()> none_left;  // a click outside closed the last menu
};

// Where the generation's games differ.
struct MenuRules {
  bool star_names = false;      // `page*` in a script names all that begin so
  bool side_steps = false;      // left, right and the wheel go to the item before or after too
  bool middle_enters = false;   // the middle button is Enter
  bool outside_keeps = false;   // a click on another menu leaves the first one showing
  bool enter_ends_edit = true;  // Enter ends the typing, after the item's `accept`
};

class MenuStage {
 public:
  // The three are the caller's and must outlive the stage.
  MenuStage(MenuSet& set, const MenuFrame& frame, MenuHost host, MenuRules rules = {});

  // The menus read again: nothing in focus, every list at its top.
  void reset();

  bool open(std::string_view name);
  void close(std::string_view name);
  void close_all();
  // The menu keys go to, or null.
  const Menu* focused() const;
  bool any_full_screen() const;
  int32_t showing() const;

  void pointer(float x, float y);
  // True when a menu had the focus. A letter typed is its character with `kCharFlag` added.
  bool key(int32_t key, bool down);
  // Time passing: call once a frame, before `draw`.
  void advance();
  void draw(std::vector<MenuPiece>& out) const;

  // Performs a script as if it were `from`'s.
  void run(const MenuScript& script, MenuSpot from);
  // The script words a game's own are made of.
  void show_items(size_t menu, std::string_view name, bool on);
  void fade_items(size_t menu, std::string_view name, bool in);
  // The list of `feeder` in the menu called `menu` (none: the one in focus) put on a row, or moved
  // by one.
  void choose(float feeder, int32_t row, std::string_view menu = {});
  void scroll(float feeder, bool down, std::string_view menu = {});

  bool typing() const { return editing_; }
  bool binding() const { return binding_; }
  int32_t focused_item(size_t menu) const { return menus_[menu].focus; }
  const MenuPlace& place(size_t menu, size_t item) const { return menus_[menu].places[item]; }
  uint32_t films() const { return films_; }

 private:
  enum class Part : uint8_t { none, back, on, page_back, page_on, thumb };
  struct Move {
    bool gliding = false, orbiting = false;
    MenuRect to;    // a glide's end; an orbit's centre in x and y
    MenuRect step;  // how far each step goes
    int32_t every_ms = 0;
  };
  struct ItemRun {
    bool over = false, over_text = false;
    int32_t fade = 0;     // 1 in, -1 out
    int32_t next_ms = 0;  // when the next step of a fade or a move is due
    int32_t row = 0;      // the row a list's keys go from: the last one pointed at or chosen
    Move move;
  };
  struct MenuRun {
    bool focused = false;
    int32_t focus = -1, cursor = -1;
    std::vector<ItemRun> items;
    std::vector<MenuPlace> places;  // by item
  };
  // A mouse button held on a list's bar or a slider's thumb.
  struct Hold {
    bool on = false;
    MenuSpot at;
    Part part = Part::none;
    int32_t next_ms = 0, faster_ms = 0, every_ms = 0;
  };

  Menu& menu_of(MenuSpot s) { return set_.menus[s.menu]; }
  MenuItem& item_of(MenuSpot s) { return menu_of(s).items[size_t(s.item)]; }
  ItemRun& run_of(MenuSpot s) { return menus_[s.menu].items[size_t(s.item)]; }
  MenuPlace& place_of(MenuSpot s) { return menus_[s.menu].places[size_t(s.item)]; }
  MenuRect rect_of(MenuSpot s) { return item_rect(menu_of(s), item_of(s)); }
  int32_t focused_index() const;
  int32_t named(std::string_view name) const;

  // Opening and closing (menu_stage.cpp).
  void activate(size_t menu);
  void close_menu(size_t menu, bool reopen);
  void step_fade(MenuSpot s);
  void step_move(MenuSpot s);

  // Scripts (menu_script.cpp).
  template <class Act>
  void each_named(size_t menu, std::string_view name, const Act& act);
  bool perform(const std::string& word, MenuArgs& args, MenuSpot from);
  void glide(MenuSpot s, const MenuRect& from, const MenuRect& to, int32_t every_ms, float share);

  // The pointer and the keys (menu_input.cpp).
  bool usable(MenuSpot s);
  bool under(MenuSpot s);
  bool on_words(MenuSpot s);
  void hover(size_t menu, int32_t only = -1);
  void enter(MenuSpot s, bool words);
  void leave(MenuSpot s);
  void focus(MenuSpot s);
  void step_focus(size_t menu, int32_t by);
  bool item_key(MenuSpot s, int32_t key);
  void menu_key(size_t menu, int32_t key);
  void outside_click(size_t menu, int32_t key);
  bool takes_click(size_t menu);
  void type_on(int32_t by);
  void start_typing(MenuSpot s);
  enum class Typed : uint8_t { more, ended, moved };
  Typed typed(MenuSpot s, int32_t key);
  void letter(MenuSpot s, std::string text, char c);
  void bound(MenuSpot s, int32_t key);

  // Lists and sliders (menu_list.cpp).
  int32_t rows(const MenuItem& i) const;
  int32_t rows_seen(MenuSpot s);
  int32_t last_first(MenuSpot s);
  Part part_at(MenuSpot s);
  int32_t row_at(MenuSpot s);
  void scroll_to(MenuSpot s, int32_t first);
  void go_to_row(MenuSpot s, int32_t row);
  bool list_key(MenuSpot s, int32_t key);
  void list_click(MenuSpot s);
  void grab(MenuSpot s);
  void let_go();
  void hold_on();
  void slide(MenuSpot s);
  bool slider_click(MenuSpot s);

  void set_value(const std::string& name, const std::string& value) {
    if (host_.set && !name.empty()) host_.set(name, value);
  }
  std::string value_of(const std::string& name) const {
    return frame_.setting && !name.empty() ? frame_.setting(name) : std::string();
  }

  MenuSet& set_;
  const MenuFrame& frame_;
  MenuHost host_;
  MenuRules rules_;
  std::vector<MenuRun> menus_;
  std::vector<int32_t> under_;  // the menus that had the focus under each open `modal` one
  float x_ = 0, y_ = 0;
  Hold hold_;
  bool editing_ = false, overtype_ = true, binding_ = false, outside_ = false;
  MenuSpot held_;                // the item typed into or waiting for a key
  int32_t second_click_ms_ = 0;  // a click before it is a double click
  uint32_t films_ = 0;
  int32_t depth_ = 0;  // scripts running inside scripts
};

}  // namespace ge::gen3
