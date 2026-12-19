// TEXT MARKUP: what a player types into a line of text to reach the glyph sheet's other cells,
// and the colour codes a printed or drawn line carries. Two passes that run at different times:
//
// GLYPH ESCAPES (`glyph_escapes`) turn typed text into glyph cells ONCE, when a command takes the
// text in (`echo`, the chat commands); what comes out is plain text, kept, sent and logged as it
// is. A cell is a byte of the classic 16 by 16 glyph sheet; in the engine's text a cell c is the
// code point c (a cell from 128 up is two UTF-8 bytes), which is what a sheet font draws
// (ui/charset_font.hpp); `cells_text` and `text_cells` cross to and from raw bytes for a wire.
// Read left to right, once (nothing the pass writes is read again):
//   ^c        c in the sheet's second set (its cell plus 128; a cell already there stays), both
//             characters taken. A caret before a space or at the end stays a caret; ^^ is the
//             second set's caret. Not read in chat (`Escapes::chat`).
//   $xHH      the cell the two hex digits spell (either case; the x lower case); 00 gives a
//             space. Any other digits: nothing is replaced.
//   $0 .. $9  the gold digits (cells 18 to 27); $[ $] the gold brackets (16, 17).
//   $G $R $Y $B $W   the round lamps: green, red, yellow, blue, white (134 135 136 137 132).
//   $( $= $) $a      the second set's bar: left end, middle, right end, knob (128 to 131).
//   $< $- $> $,      the first set's bar (29 30 31) and its small dot (28).
//   $. $b $c $d      the second set's dot (156), the solid block (139), the small arrow (141).
//   $\ $:            the arrow mark (13); a line break (10).
//   $$ $^            a dollar sign, a caret, as typed.
// The letters are case sensitive. A dollar sign before anything else, or at the end, stays as it
// is and the scan reads on from the next character.
//
// COLOUR CODES stay in the text and are read every time it is printed or drawn; they take no room
// (width, wrapping, centring and selection measure only the letters shown):
//   &cRGB     the colour of what follows: red, green and blue, one hex digit each (either case;
//             the c lower case), a level 0 to 15 (drawn as 17 times the digit, so f is full).
//   &r        back to the text's own colour.
//   ^0 .. ^9  one of ten fixed colours (black, red, green, yellow, blue, cyan, magenta, white,
//             orange, grey): the engine's older codes, read alongside.
// A code that is not whole (an ampersand before anything else, a bad digit, too few characters)
// is shown as typed. A colour lasts to the next code or the end of the text it came in, across
// its line breaks (a print of several lines carries it into each: `carry_code`), and tints every
// glyph, the second set's too: the colour takes the place of the text's own (a line kind's
// colour, a HUD element's ink), which the glyph's own shading multiplies.
//
// The settings (`add_markup_cvars`): con_escapes (whether echo and chat read the glyph escapes;
// 0 by default, a game whose players write them turns it on) and con_colorcodes (whether the
// & codes are read: 0 shown as typed, 1 coloured, 2 removed but drawn in the text's own colour).
//
// ge:summary Text markup: glyph escapes (^x second set, $xHH, $0-$9 gold digits, lamps, bars)
// ge:summary and colour codes (&cRGB, &r, ^0-^9) read into runs of shown text
// ge:keywords markup glyph-escapes fun-chars second-set gold-digits golden-numbers lamps
// ge:keywords colour-codes color-codes colour-runs tint con_escapes con_colorcodes caret dollar
// ge:keywords ampersand cells glyph-cells cells_text text_cells shown_text carry_code welcome
// ge:skill console ui
// ge:test tests/console_markup_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::console {

class Cvars;

// ---- glyph escapes -------------------------------------------------------------------------

enum class Escapes : uint8_t {
  all,   // every escape: echo, a setting's value, HUD text a player writes
  chat,  // the dollar escapes only: a caret in chat is sent as a caret
};

// `text` with its escapes turned into glyph cells (as code points; see above).
std::string glyph_escapes(std::string_view text, Escapes mode = Escapes::all);

// One cell appended as its code point.
void append_cell(std::string& out, uint8_t cell);

// Raw bytes (a wire's, a file's) as the engine's text: byte b is the code point b.
std::string cells_text(std::string_view bytes);
// The engine's text as raw bytes: each code point below 256 its byte, any other a '?'.
std::string text_cells(std::string_view text);

// ---- colour codes --------------------------------------------------------------------------

// A colour a code sets, 0..255 a channel; `own` for none (the text's own colour).
struct Tint {
  bool own = true;
  uint8_t r = 255, g = 255, b = 255;
  bool operator==(const Tint&) const = default;
};

// Which codes are read.
struct CodeRules {
  bool digits = true;  // ^0 .. ^9
  bool rgb = true;     // &cRGB and &r
  bool tint = true;    // false: the codes are removed but every run keeps the text's own colour
};

// The rules con_colorcodes gives (0, 1, 2; see above), the digit codes always read.
CodeRules code_rules(int color_codes);

// The length of the code at `text[i]` (2 or 5), or 0 when none starts there; `tint` gets what it
// sets.
size_t code_at(std::string_view text, size_t i, const CodeRules& rules, Tint& tint);

// A piece of shown text and its colour.
struct MarkedRun {
  std::string_view text;
  Tint tint;
};

// Reads `text` a run at a time, without allocating: each run is the text between two codes.
class MarkupScan {
 public:
  MarkupScan(std::string_view text, const CodeRules& rules, Tint start = {});
  // The next run of shown text (never empty); false at the end.
  bool next(MarkedRun& out);
  // The colour after the last code read.
  Tint tint() const { return tint_; }

 private:
  std::string_view text_;
  CodeRules rules_;
  Tint tint_;
  size_t at_ = 0;
};

// `text` with its codes taken out: the letters shown.
std::string shown_text(std::string_view text, const CodeRules& rules = {});

// The colour at the end of `text`, starting from `start`.
Tint tint_after(std::string_view text, const CodeRules& rules, Tint start = {});

// The code that sets `tint` again at the start of a following line ("" for the own colour).
std::string carry_code(const Tint& tint);

// ---- settings ------------------------------------------------------------------------------

struct MarkupSettings {
  bool escapes = false;  // con_escapes
  int color_codes = 1;   // con_colorcodes
};

// con_escapes and con_colorcodes, bound to `s` (which must outlive `cvars`).
void add_markup_cvars(Cvars& cvars, MarkupSettings& s);

}  // namespace ge::console
