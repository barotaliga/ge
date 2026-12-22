// THE MENU LANGUAGE READ: a game's HUD, menus, notebooks and briefings written as text files, read
// into a plain model that `menu_draw.hpp` lays out on the 640 x 480 field. The files go through the
// C-like preprocessor (script_reader.hpp), so includes, defines and `$evalfloat( )` sums work.
//
// - **A list file** names the menu files to read: `{ loadMenu { "ui/hud.menu" } ... }`.
// - **A menu file** is one block of `assetGlobalDef { }` (the pictures, fonts, sounds and fades all
//   menus share) and `menuDef { }` blocks, each with its own words and `itemDef { }` blocks. Words
//   are matched whatever their case; numbers may carry a minus mark; a colour is four numbers.
// - **Order counts**: a menu starts with the fades the global block has set by then, and the global
//   block of a later file writes over an earlier one's.
// - **Rectangles**: a full-screen menu is 0 0 640 480 whatever it says; an item's rectangle is
//   relative to its menu's, past the menu's border.
// - **A setting's value deciding an item**: `cvarTest` names the setting and one of `enableCvar`,
//   `disableCvar`, `showCvar` and `hideCvar` lists the values (the last of the four counts).
// - **Scripts** (`action`, `onOpen`, `mouseEnter`, ...) are kept as their words in order, `;` one
//   of them: what each command takes is known only as it runs.
// - **A game's own words** (`MenuWords`) are written as the kit's are: the word, what follows it
// and
//   what it sets; one with no setter is kept in `more`. A game's word stands before the kit's.
//   `later_menu_words` are those the generation's later games agree on: a text read from a file
//   (`textfile`) and its font whatever its size (`textfont`), a rectangle moved (`origin`), colour
//   ranges by share (`addColorRangeRel`), keys with a script of their own (`execKey`), a script on
//   Enter in a field (`accept`), a model's frames played (`model_animplay`), a handwriting font.
// - **Faults** name the file and the line. An unknown word is passed over; a value that does not
//   read loses its menu and the rest of its file, as it does in the games.
//
// ge:summary A gen3 game's menu files (HUD, menus) read into a plain model of menus and items
// ge:keywords menu-file menudef itemdef assetglobaldef loadmenu hud-file menu-language menu-script
// ge:keywords ownerdraw feeder cvartest showcvar read_menu read_menu_list menuwords menuset
// ge:skill gen3 ui
// ge:test tests/gen3_menu_file_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/script_reader.hpp"

namespace ge::gen3 {

using MenuColour = std::array<float, 4>;
// A script's or a value list's words in order.
using MenuScript = std::vector<std::string>;

struct MenuRect {
  float x = 0, y = 0, w = 0, h = 0;
};

// The item types every game shares, by the number `type` gives; a game may use numbers past them.
enum MenuItemType : int32_t {
  kMenuText = 0,
  kMenuButton = 1,
  kMenuEdit = 4,
  kMenuList = 6,
  kMenuModel = 7,
  kMenuOwner = 8,
  kMenuNumberEdit = 9,
  kMenuSlider = 10,
  kMenuYesNo = 11,
  kMenuChoice = 12,
  kMenuBind = 13,
};
enum MenuFill : int32_t {
  kMenuFillNone,
  kMenuFillColour,
  kMenuFillGradient,
  kMenuFillPicture,
  kMenuFillTeam,
  kMenuFillFilm,
};
enum MenuBorder : int32_t {
  kMenuBorderNone,
  kMenuBorderFull,
  kMenuBorderTopBottom,
  kMenuBorderSides,
  kMenuBorderGradient,
};
enum MenuAlign : int32_t {
  kMenuLeft,
  kMenuCentre,
  kMenuRight,
  kMenuCentreWithValue,  // the text and its setting's value centred together
};
enum MenuTextStyle : int32_t {
  kMenuPlain,
  kMenuBlink,
  kMenuPulse,
  kMenuShadow,
  kMenuOutline,
  kMenuOutlineShadow,
  kMenuShadowMore,
};

// A word the kit has no meaning for, with what followed it.
struct MenuExtra {
  std::string word;
  std::vector<float> numbers;
  std::vector<std::string> texts;
};

// What a menu and an item both are: a box with a fill and a border.
struct MenuBox {
  std::string name, group;
  MenuRect rect;
  int32_t fill = kMenuFillNone;
  int32_t border = kMenuBorderNone;
  float border_size = 1;
  MenuColour fore{1, 1, 1, 1}, back{}, border_colour{}, outline{};
  bool fore_set = false;   // the file (or a script) gave `fore`: a picture is tinted by it
  std::string background;  // a picture's name
  std::string film;
  bool visible = false;
  int32_t owner = 0;        // the number of what the game draws here
  int32_t owner_flags = 0;  // shown only while the game says one of these holds
  std::vector<MenuExtra> more;
};

struct MenuColumn {
  int32_t at = 0, width = 0, most_letters = 0;
};

// A value a choice may hold and the words shown for it.
struct MenuChoice {
  std::string shown;
  std::string text;
  float number = 0;
};

// The colour an item the game draws takes while its value is within `low` to `high`.
struct MenuColourRange {
  float low = 0, high = 0;
  MenuColour colour{};
  bool share = false;  // the value read as a share of the most it can be
};

enum class MenuTest : uint8_t { none, enable, disable, show, hide };

struct MenuItem : MenuBox {
  int32_t type = kMenuText;
  std::string text;
  bool has_text = false;  // `text` was given, empty or not
  int32_t align = kMenuLeft;
  int32_t text_align = kMenuLeft;
  float text_x = 0, text_y = 0;
  float text_scale = 0.55f;
  int32_t text_style = kMenuPlain;
  int32_t font = 0;  // a game's own font number; 0 picks one by `text_scale`
  bool wrapped = false, auto_wrapped = false;
  bool decoration = false;     // never under the pointer or in focus
  bool keeps_setting = false;  // a game's word: a yes or no item acts and changes nothing
  std::string setting;         // the setting it shows and changes
  std::string test_setting;
  MenuTest test = MenuTest::none;
  MenuScript test_values;
  float special = 0;  // a list's feeder, or a number the game's drawing reads
  std::vector<MenuColourRange> ranges;
  // An edit field's and a slider's.
  float least = 0, most = 0, initial = 0;
  int32_t most_letters = 0, most_shown = 0;
  // A list's.
  bool sideways = false, pictures = false, not_selectable = false;
  float element_w = 0, element_h = 0;
  std::vector<MenuColumn> columns;
  // A choice's.
  std::vector<MenuChoice> choices;
  bool choices_are_text = false;
  // A model's or a picture's.
  std::string model, picture;
  std::array<float, 3> model_origin{};
  float model_fov_x = 0, model_fov_y = 0;
  int32_t model_angle = -1;  // -1: any the caller likes
  int32_t model_turn = 0;    // the milliseconds between its one-degree turns; 0: still
  int32_t model_first = 0, model_frames = 0;  // the frames it plays and wraps over; 0: none
  float model_rate = 0;                       // frames a second
  std::string focus_sound;
  MenuScript action, double_click, on_focus, leave_focus;
  MenuScript accept;  // Enter while its text is being edited
  MenuScript mouse_enter, mouse_exit, mouse_enter_text, mouse_exit_text;
};

// A key with a script of its own while the menu has the focus.
struct MenuKey {
  int32_t key = 0;  // a letter as written, or a key's number
  MenuScript script;
};

struct Menu : MenuBox {
  bool full_screen = false, popup = false, closes_outside = false;
  bool modal = false;  // a game's word: closed, the menu that had the focus before opens again
  std::string font, sound_loop;
  MenuColour focus_colour{}, disabled_colour{};
  float fade_clamp = 0, fade_amount = 0;
  int32_t fade_cycle = 0;  // milliseconds between two steps of a fade
  MenuScript on_open, on_close, on_escape;
  std::vector<MenuKey> keys;
  std::vector<MenuItem> items;
};

struct MenuFont {
  std::string name;
  int32_t points = 0;  // 0: not given
};

// What all menus share.
struct MenuGlobals {
  MenuFont font, small_font, big_font, handwriting;
  std::string cursor, gradient;
  std::string enter_sound, exit_sound, buzz_sound, focus_sound;
  float fade_clamp = 0, fade_amount = 0;
  int32_t fade_cycle = 0;
  float shadow_x = 0, shadow_y = 0;
  MenuColour shadow_colour{};
  std::vector<MenuExtra> more;
};

// What followed a word: its numbers, texts and script, each in order.
struct MenuValues {
  std::vector<float> numbers;
  std::vector<std::string> texts;
  MenuScript script;
};

// A word of a block: `takes` says what follows it, a letter for each: `f` a number, `s` a text (or
// any one word), `c` a colour (four numbers), `r` a rectangle (four numbers), `{` a script or a
// list of values, `p` a braced list of pairs of texts, `n` one of pairs of a text and a number,
// `t` a count and then that many threes of numbers.
template <class Block>
struct MenuWord {
  std::string word;
  std::string takes;
  std::function<void(Block&, const MenuValues&)> set;  // empty: kept in the block's `more`
};

// A game's own words.
struct MenuWords {
  std::vector<MenuWord<MenuGlobals>> globals;
  std::vector<MenuWord<Menu>> menu;
  std::vector<MenuWord<MenuItem>> item;
};

// The words the generation's later games add to the language; `open` reads the texts files hold.
MenuWords later_menu_words(ScriptOpen open);

struct MenuSet {
  MenuGlobals globals;
  std::vector<Menu> menus;
  std::vector<std::string> faults;
};

// Reads the menu file at `path` onto the end of `into`: false when it cannot be opened or a value
// did not read (`into.faults` says where).
bool read_menu(const std::string& path, const ScriptOpen& open, const MenuWords& words,
               MenuSet& into);

// The menu files the list at `path` names, in order; false when it cannot be opened.
bool menu_list(const std::string& path, const ScriptOpen& open, std::vector<std::string>& files);

// Reads every menu file the list at `path` names; false when the list or any file did not read.
bool read_menu_list(const std::string& path, const ScriptOpen& open, const MenuWords& words,
                    MenuSet& into);

// The menu called `name`, whatever its case: the first, or null.
Menu* find_menu(MenuSet& set, std::string_view name);

}  // namespace ge::gen3
