// THE LETTER KIT: how a classic game writes its menu words, drawn into the draw list (the
// numbers alone are `charset/letter_walk.hpp`). Every game keeps its own letters and spacing
// numbers; the engine gives each the walk and the boxes.
//
//   - A MENU CANVAS is the fixed screen a menu is laid out on (320 units wide), placed on the
//     window by an origin and one scale; every rectangle below is in canvas units.
//   - A GLYPH SHEET (16 x 16 cells, `charset::sheet_cell`) writes text one glyph a box at a
//     fixed advance, in its first set or its second (`SheetWriter::line`), or twice the size from
//     its second set (`SheetWriter::big`), for a word a game has no letters for.
//   - A LETTER SET is one picture a character, laid out by the game's gap rule (`lay_out`).
//     A word to draw is a list of PIECES, back to front: a frame built from repeated strips
//     first, then the letters; each piece is part of a picture, with a shade.
//   - TONED COPIES of a set in half colour or grey (`TonedSets`), made once and made again
//     when the set is cut again.
//   - WORD HOOKS: a game may draw a menu row's word in its own letters; when it cannot, the row
//     is written big from the sheet.
//
// Pictures are sampled nearest at density 1 or less, so a pack's own pixels stay crisp, and
// filtered when finer; no edge is feathered.
//
// ge:summary The letter kit drawn: a menu canvas, glyph sheet text (both sets, big), letter
// ge:summary sets laid out by a gap rule, word pieces, toned copies, a game's word hooks
// ge:keywords letter-kit menu-canvas glyph-sheet conchars second-set big-text letter-set
// ge:keywords word-pieces frame strip shade toned grey half-colour word-hooks menu-word
// ge:skill ui
// ge:test tests/ui_letter_kit_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "charset/letter_walk.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace ge::ui {

// The menu's fixed screen on the window: canvas (u, v) lands at origin + (u, v) x scale.
struct MenuCanvas {
  static constexpr float kWidth = 320.0f;
  float scale = 1;  // window px per canvas unit
  Vec2 origin;
  Rect to_window(Rect r) const;
};

// A 16 x 16 glyph sheet: the picture, how fine it is, and how wide a glyph is drawn.
struct GlyphSheet {
  float glyph_width = 8;  // canvas units a glyph takes and advances
  float density = 1;      // texels per canvas unit: 1 for the pack's own sheet
  const Image* image = nullptr;
};

// Writes from one sheet onto one canvas of one draw list.
class SheetWriter {
 public:
  SheetWriter(DrawList& out, const MenuCanvas& canvas, const GlyphSheet& sheet)
      : out_(out), canvas_(canvas), sheet_(sheet) {}
  // One code with its top-left at `at`; byte 0 and the space leave nothing.
  void glyph(Vec2 at, uint8_t code, float opacity = 1) const;
  // A line one glyph width a character, all in the first set or all in the second.
  void line(Vec2 at, std::string_view text, bool second, float opacity = 1) const;
  // Twice the cells' size, from the second set: a menu word with no letters of its own.
  void big(Vec2 at, std::string_view text) const;

 private:
  Box cell_box(Rect place, uint8_t code) const;
  DrawList& out_;
  const MenuCanvas& canvas_;
  const GlyphSheet& sheet_;
};

struct LetterSet {
  std::map<char, Image> pictures;
  float density = 1;
  const Image* picture(char c) const;
  std::optional<float> width_of(char c) const;  // canvas units
  float height_of(char c) const;
};

charset::WordSpan lay_out(const LetterSet& set, std::string_view word, const charset::GapRule& gap,
                          bool want_edges);

// The set the focused look writes in: `focused` when it has `key` (the frame's left end, or
// the letter wanted), else `plain`.
const LetterSet& set_for_look(const LetterSet& plain, const LetterSet* focused, bool focus,
                              char key);

struct WordPiece {
  const Image* picture = nullptr;
  float density = 1;
  float x = 0;      // canvas units from the word's left edge
  float from = 0;   // the first column of the picture used, canvas units
  float width = 0;  // canvas units used
  float shade = 1;  // multiplies the picture's colour
};

// `strip` repeated from `from_x` to `to_x`, the last copy cut short.
void add_strip(std::vector<WordPiece>& pieces, const Image& strip, float density, float from_x,
               float to_x, float shade = 1);
// Each letter of `word` at its edge from `lay_out`.
void add_letters(std::vector<WordPiece>& pieces, const LetterSet& set, std::string_view word,
                 std::span<const float> edges, float shade = 1);
void draw_pieces(DrawList& out, const MenuCanvas& c, Vec2 at, std::span<const WordPiece> pieces);

// Copies of letter sets in less colour, kept per set and level.
class TonedSets {
 public:
  const LetterSet& of(const LetterSet& set, charset::ColourLevel level);

 private:
  struct Kept {
    const LetterSet* source = nullptr;
    charset::ColourLevel level = charset::ColourLevel::full;
    const uint8_t* first_pixels = nullptr;
    size_t count = 0;
    LetterSet copy;
  };
  std::list<Kept> kept_;  // a list: a copy handed out stays where it is
};

// A game's own menu words: `draw` answers whether it drew the row's word, `width` its width in
// canvas units (0: none).
struct WordHooks {
  std::function<bool(DrawList&, const MenuCanvas&, std::string_view row, Vec2 at, bool focused,
                     charset::ColourLevel)>
      draw;
  std::function<float(std::string_view row)> width;
};

// The row's word in the game's letters, or `text` written big by `fallback`.
void draw_row_word(const WordHooks* hooks, const SheetWriter& fallback, DrawList& out,
                   const MenuCanvas& c, std::string_view row, std::string_view text, Vec2 at,
                   bool focused, charset::ColourLevel level);
float row_word_width(const WordHooks* hooks, std::string_view row);

}  // namespace ge::ui
