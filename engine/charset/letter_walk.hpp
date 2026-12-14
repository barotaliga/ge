// THE LETTER KIT'S ARITHMETIC: the pure half of how a game writes its menu words, with no
// picture in sight, so a test or a lab reads the numbers alone (the drawing half is
// `ui/letter_kit.hpp`).
//
//   - A GLYPH SHEET is a square picture of 16 by 16 cells in reading order: byte b sits at
//     column b mod 16, row b div 16. A cell is 8 canvas units on a side; an upscaled sheet is
//     finer by a whole density, so its cells are 8 x density texels. The sheet's SECOND SET is
//     the same code with the top bit set (the classic menu's other colour for its labels).
//   - A LETTER WALK lays a word out from per-letter widths by a game's own GAP RULE: one gap
//     between touching letters, another across a space that may depend on the next letter. A
//     FRAMED walk instead lays the word on a frame: it starts at the frame's left end, every
//     letter takes its own cell, a space a fixed cell, and the frame's right end closes it.
//     A width of 0 means the word cannot be written.
//   - COLOUR LEVELS: full, half or none. A picture's pixels keep their luma and a share of
//     their colour (one half, or none), rounded and clamped; alpha is left alone.
//   - A LABEL with only its first letter capital: "MOUSE SPEED" reads "Mouse speed".
//
// ge:summary The letter kit's numbers: glyph sheet cells, the second set, letter walks with a
// ge:summary game's gap rule or on a frame, colour levels, first-letter-capital labels
// ge:keywords letter-kit glyph-sheet cell second-set conchars letter-walk spacing gap kerning
// ge:keywords frame colour-level desaturate grey luma half-colour label capital first-capital
// ge:skill ui
// ge:test tests/charset_letter_walk_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::charset {

inline constexpr int kSheetSide = 16;      // cells across and down a glyph sheet
inline constexpr float kCellUnits = 8.0f;  // a cell's side in canvas units

// Where one code's cell lies in a sheet, in texels.
struct SheetCell {
  float x = 0, y = 0;
  float side = 0;
};
SheetCell sheet_cell(uint8_t code, float density);

// The code in the sheet's second set (codes from 128 up are already there).
uint8_t second_set(uint8_t code);

// Byte 0 and the space take their advance but leave no mark.
bool leaves_no_mark(uint8_t code);

// The gap a game puts before a letter: `next` is the letter about to be placed, `after_space`
// whether a space came between it and the letter before.
using GapRule = std::function<float(char next, bool after_space)>;

// A letter's width in canvas units, or none when the set has no picture for it.
using WidthOf = std::function<std::optional<float>(char)>;

// What a walk gives back: the word's width (0: it cannot be written) and, when asked, each
// character's left edge (a space's stays 0; a framed walk adds one more, the right end's).
struct WordSpan {
  float width = 0;
  std::vector<float> edges;
  bool written() const { return width > 0; }
};

WordSpan walk_letters(std::string_view word, const WidthOf& width_of, const GapRule& gap,
                      bool want_edges);

// A word on a frame: the frame's ends' widths and the cell a space takes.
struct FrameSpec {
  float left_end = 0;
  float right_end = 0;
  float space_cell = 0;
};
WordSpan walk_on_frame(std::string_view word, const WidthOf& cell_of, const FrameSpec& frame,
                       bool want_edges);

enum class ColourLevel : uint8_t { full, half, grey };

// Takes colour out of RGBA bytes in place, by `level` (full leaves them as they are).
void reduce_colour(std::span<uint8_t> rgba, ColourLevel level);

// The first letter that is not a space kept as written, every later capital made small.
std::string first_capital_only(std::string_view label);

}  // namespace ge::charset
