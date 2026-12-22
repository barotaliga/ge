// THE GENERATION'S DRAWN FONTS: `fonts/fontImage_<points>.dat`, 256 letters cut from one or more
// 256 x 256 pictures, and the rules its menus and HUDs measure and place text by. No GPU: a text is
// laid out as boxes with a picture's name and share.
//
// - **The file** is a record of 20 bytes of measures, 16 of the picture's share, a number and the
//   picture's name for each letter (80 bytes in all), then the font's own scale (48 over its
//   points, since a text's scale is told against a font of 48 points) and its name.
// - **Which font** (`MenuFonts::pick`): a font asked for by number (1 normal, 2 big, 3 small, 4
//   handwriting) or, by 0, one by the text's scale: small up to `small_limit`, big past
//   `big_limit` (from it on, with `big_at_limit`), else the normal one. One never read draws
//   nothing and measures nothing.
// - **Width** is the letters' advances added up, **height** the tallest letter's in the text, both
//   cut to a whole number of field units; a colour mark (`^1`) takes no room.
// - **A letter's box** hangs from the baseline by the letter's top. A colour mark changes the
//   colour, never the opacity.
// - **Shadows**: styles 3 and 6 lay a black copy of each letter 1 or 2 units right and down.
//
// ge:summary The generation's font files, text measured by them and laid out as letter boxes
// ge:keywords menu-font fontimage glyph text-width text-height textscale smallfont bigfont
// ge:keywords handwriting shadowed colour-mark baseline read_menu_font menu_letters menufonts
// ge:skill gen3 ui
// ge:test tests/gen3_menu_draw_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/menu_file.hpp"

namespace ge::gen3 {

struct MenuGlyph {
  int32_t height = 0, top = 0, advance = 0;
  int32_t w = 0, h = 0;                  // its box in the picture's texels
  float s1 = 0, t1 = 0, s2 = 0, t2 = 0;  // its share of the picture
  std::string picture;
};

struct MenuFontSheet {
  std::array<MenuGlyph, 256> glyphs;
  float scale = 0;
};

// A font file's path for a size (12 when none is given).
std::string menu_font_path(int32_t points);
// Reads a font file's bytes: false when they are not one (`out` untouched).
bool read_menu_font(std::span<const uint8_t> bytes, MenuFontSheet& out);

struct MenuFonts {
  MenuFontSheet normal, small, big, handwriting;
  float small_limit = 0.25f, big_limit = 0.4f;
  bool big_at_limit = false;
  int32_t first_drawn = 0;  // letters below it take no room when drawn, though they are measured

  const MenuFontSheet& pick(float scale, int32_t number = 0) const;
  // The widths and heights the menus place text by; `most` letters at most, 0 for all.
  int32_t width(std::string_view text, float scale, int32_t number = 0, int32_t most = 0) const;
  int32_t height(std::string_view text, float scale, int32_t number = 0, int32_t most = 0) const;
};

// The fonts the global block asks for, read through `open`; one missing stays empty.
void open_menu_fonts(const MenuGlobals& globals, const ScriptOpen& open, MenuFonts& out);

struct MenuLetter {
  MenuRect rect;
  float s1 = 0, t1 = 0, s2 = 0, t2 = 0;
  MenuColour colour{};
  std::string_view picture;  // the font sheet's own text
};

struct MenuTextRun {
  std::string text;
  float x = 0, y = 0;  // the left edge and the baseline
  float scale = 0;
  int32_t font = 0;
  int32_t style = 0;
  int32_t most = 0;  // letters drawn at most; 0: all
  MenuColour colour{};
};

// `run`'s letters as boxes, each shadow before its letter, onto the end of `out`.
void menu_letters(const MenuFonts& fonts, const MenuTextRun& run, std::vector<MenuLetter>& out);

}  // namespace ge::gen3
