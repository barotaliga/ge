// A MENU LAID OUT: one menu of a menu file (menu_file.hpp), as it stands now, turned into the
// pieces of a picture on the generation's 640 x 480 field, back to front: fills, pictures, texts,
// films, models and the items the game draws itself. A HUD needs this and the reader alone. No GPU
// and no state: what is open, faded or moved is in the menu handed in, what is in focus in
// `MenuView`, and all that only the game knows is asked through `MenuFrame`.
//
// - **What shows**: a menu when it is visible (or `forced`) and one of its owner flags holds. An
//   item with owner flags shows by them and not by `visible`; then its setting's test must pass
//   (values compared as texts whatever their case; `show`: one is the setting's, `hide`: none is).
// - **A box**: its fill inside its border (colour, gradient picture, picture tinted by `forecolor`
//   when given, the team's colour, a film), then the border: four sides, two of them, or two
//   gradient bars. A fill with a picture lays the picture in the fill's colour. The sides of a full
//   border lie over its top and bottom at the corners.
// - **Text** stands at the item's text offsets from its rectangle (past its border): `text_x` is
//   the left edge, the middle or the right edge by its alignment, `text_y` the baseline.
//   `autowrapped` ends a line at the last space, tab or line end before it grows past the
//   rectangle's width (a longer word runs on), lines the tallest letter of the whole text and 5
//   apart; `wrapped` ends them at carriage returns alone.
// - **Colour**: an item in focus swings between the menu's focus colour and 0.8 of it, a blinking
//   text swings for a fifth of a second and rests for one, and one whose setting does not enable it
//   takes the menu's disabled colour.
// - **An item the game draws** (`kMenuOwner`) comes out as a piece naming its number, with the
//   first colour range its value falls in, else its own colour, times `owner_alpha`; an item with a
//   text too draws the text first and stands 8 units past it. An item of a type the kit does not
//   know comes out the same way, its `type` telling the game what it is.
//
// ge:summary A gen3 menu or HUD laid out as fills, pictures, texts and the game's own pieces
// ge:keywords menu-draw draw_menu menu-pieces hud-layout ownerdraw colour-range autowrapped
// ge:keywords showcvar listbox slider yesno focus-colour menuframe menuview item_shows
// ge:skill gen3 ui
// ge:test tests/gen3_menu_draw_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/menu_file.hpp"
#include "gen3/menu_font.hpp"

namespace ge::gen3 {

enum class MenuPieceKind : uint8_t { fill, picture, text, film, model, owner };

struct MenuPiece {
  MenuPieceKind kind = MenuPieceKind::fill;
  MenuRect rect;
  MenuColour colour{1, 1, 1, 1};   // a material's only where its script takes the vertices' colour
  std::string picture;             // a picture's, a film's or a model's name
  MenuTextRun text;                // a text's
  const MenuItem* item = nullptr;  // a model's or an owner's: its number, flags, align and scale
  float text_x = 0, text_y = 0;    // an owner's own text offsets from `rect`
};

// One cell of a list's row: a picture when it names one, else its text.
struct MenuCell {
  std::string text, picture;
};

// The pictures lists and sliders are drawn with.
struct MenuArt {
  std::string bar = "ui/assets/scrollbar.tga";
  std::string up = "ui/assets/scrollbar_arrow_up_a.tga";
  std::string down = "ui/assets/scrollbar_arrow_dwn_a.tga";
  std::string left = "ui/assets/scrollbar_arrow_left.tga";
  std::string right = "ui/assets/scrollbar_arrow_right.tga";
  std::string thumb = "ui/assets/scrollbar_thumb.tga";
  std::string slider = "ui/assets/slider2.tga";
  std::string slider_thumb = "ui/assets/sliderbutt_1.tga";
};

// What the game answers while its menus are laid out; one left empty answers nothing, false or 0.
struct MenuFrame {
  const MenuFonts* fonts = nullptr;
  const MenuGlobals* globals = nullptr;
  int32_t time_ms = 0;
  std::function<std::string(std::string_view name)> setting;
  std::function<bool(int32_t flags)> holds;               // any of these owner flags
  std::function<float(int32_t owner, bool share)> value;  // what a colour range reads
  std::function<int32_t(int32_t owner, float scale)> owner_width;
  std::function<MenuColour()> team_colour;
  std::function<int32_t(float feeder)> rows;
  std::function<MenuCell(float feeder, int32_t row, int32_t column)> cell;
  std::function<std::string(std::string_view command)> bound_keys;  // the keys' names, as shown
  MenuArt art;
  std::string yes = "Yes", no = "No";
  float owner_alpha = 1;
  bool returns_are_spaces = false;  // a carriage return in an auto-wrapped text is a space
  bool rows_by_offset = false;      // a list's row texts moved by the item's text offsets
};

// Where one item of a menu stands that the file does not say.
struct MenuPlace {
  int32_t first_row = 0, chosen_row = 0;  // a list's
  int32_t cursor = 0, first_letter = 0;   // an edited text's
  float thumb = -1;  // where a list's thumb is held along its bar; below 0: by `first_row`
};

struct MenuView {
  int32_t focus = -1;                 // the item in focus
  bool editing = false;               // its text is being typed
  bool overtype = false;              // the cursor a `_` rather than a `|`
  bool binding = false;               // it waits for a key
  std::span<const MenuPlace> places;  // by item; past its end all zero
};

inline constexpr float kMenuScrollSize = 16;
inline constexpr float kMenuSliderWidth = 96;

// Whether the item's setting lets it be used or be seen, by `test`'s two kinds.
bool item_enabled(const MenuItem& item, const MenuFrame& frame);
bool item_shows(const MenuItem& item, const MenuFrame& frame);
// The item's rectangle on the field.
MenuRect item_rect(const Menu& menu, const MenuItem& item);
// The box its text fills, `y` its top: empty when it has none. A wrapped text's is as wide as the
// whole text on one line.
MenuRect item_text_box(const Menu& menu, const MenuItem& item, const MenuFrame& frame);
// The left end of a slider's bar.
float slider_left(const Menu& menu, const MenuItem& item, const MenuFrame& frame);
// The words an item's setting is shown as (yes or no, a choice's, a bound key's, the value).
std::string item_value(const MenuItem& item, const MenuFrame& frame);

// `menu`'s pieces onto the end of `out`, nothing when it does not show.
void draw_menu(const Menu& menu, const MenuFrame& frame, const MenuView& view,
               std::vector<MenuPiece>& out, bool forced = false);
// Every menu of `set` in order, none in focus: a HUD.
void draw_menus(const MenuSet& set, const MenuFrame& frame, std::vector<MenuPiece>& out);

}  // namespace ge::gen3
