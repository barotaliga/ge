// A PAGE OVER THE WHOLE WINDOW IN A GAME'S OWN LETTERS: what every list page laid out in cells of
// one size shares (DEMOS, JOIN A GAME). A look hands in its letters once (`LetterKit`) and draws
// only its backdrop and its own buttons; the page's layout writes on the sheet in letters and
// lines, so a larger window holds more rows, not larger letters. Here are the words cut to their
// room, the title, the foot (one line of what the page says over its keys, clear of the look's
// buttons) and the panel where the player arranges the list's columns.
//
// ge:summary Whole-window list pages in a game's letter cells: the kit, title, foot, columns panel
// ge:keywords menu full-screen letters sheet kit cells list-page foot keys ink columns-panel
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/list_columns.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::menu {

// How a word is written: a label (the look's quieter set), a value, one lit, one faded.
enum class LetterInk : uint8_t { label, value, lit, faded };

struct LetterKit {
  float w = 8, h = 8, pitch = 10;  // a letter's cell and a line's height, px
  float title_h = 20;              // the title's height, px
  // The foot left to the look's own buttons, px: the words keep `foot_side` clear of both edges,
  // or, in a window too narrow for that, stand `foot_h` higher.
  float foot_side = 0, foot_h = 0;
  bool centred = false;  // the foot's words about the middle, else from the left
  std::string caret;     // after the words typed, blinking

  std::function<std::string(std::string_view)> plain;  // a text in letters the look can write
  std::function<void(std::string_view, float x, float y, LetterInk)> text;
  std::function<void(std::string_view, float x, float y)> title;
  std::function<float(std::string_view)> title_wide;           // null: two cells a letter
  std::function<void(const ge::ui::Rect& row, float x)> mark;  // the selected row, its words at `x`
};

// `s` in `n` letters: its start, or its end (what was typed last, a folder's own name).
std::string cut_text(std::string s, size_t n);
std::string cut_front(std::string s, size_t n);
// `s` against the right edge of `n` letters.
std::string pad_left(const std::string& s, size_t n);
// `keys` packed into lines of at most `n` letters.
std::vector<std::string> pack_keys(std::span<const std::string_view> keys, size_t n);

// Where a list stands between two heights, with a panel (a board, the columns) beside it, or under
// it where the window is narrow.
struct ListRoom {
  bool beside = true;
  float top = 0, w = 0;  // the heads' line; the list's width
  size_t chars = 0;      // the list's letters
  float rows = 0;        // the first row
  float range = 0;       // the line of the range's words, under the last row
  int fits = 1;
  ge::ui::Rect panel;  // no height: no room for one
};

// A line of a panel, already in letters the look can write; no words: a gap.
struct SheetLine {
  std::string words;
  LetterInk ink = LetterInk::value;
};

struct LetterSheet {
  ge::ui::DrawList& list;
  const LetterKit& k;
  int width = 0, height = 0;  // the window, px
  float left = 0, right = 0;  // the words' edges, px

  LetterSheet(ge::ui::DrawList& on, const LetterKit& kit, int w, int h);

  float inner() const { return right - left; }
  size_t chars(float px) const;
  float wide(size_t n) const { return k.w * static_cast<float>(n); }
  void put(const std::string& s, float x, float y, LetterInk ink) const { k.text(s, x, y, ink); }
  void to_right(const std::string& s, float x, float y, LetterInk ink) const;
  void middle(const std::string& s, float y, LetterInk ink) const;
  // A row's box from `x`, marked when it is the selected one.
  ge::ui::Rect row(float x, float y, float across, bool on) const;

  // The page's title at the top; the line under it.
  float title(std::string_view words) const;
  // The foot: `says` (lit when it is news) over the keys, each hint its key in the value's ink and
  // then what it does ("t spectate"). Its top edge.
  float foot(const std::string& says, bool news, std::span<const std::string_view> keys) const;
  float foot(const std::string& says, bool news, std::initializer_list<std::string_view> k_) const {
    return foot(says, news, std::span(k_.begin(), k_.size()));
  }
  // The whole window for a match's board: `picture` (its map's, null: none yet) covering black, a
  // darker band across the top for a title and two lines and one across the foot for the words
  // there. The top band's lower edge.
  float behind_board(const ge::ui::Image* picture) const;
  // Letters enough across for a panel beside the list.
  bool beside() const { return chars(inner()) >= 74; }
  // The words searched for from `x` over `across` px, `hint` while there are none; the caret blinks
  // by `t` seconds while `typing`. Its box, a button for the page.
  ge::ui::Rect search_box(const std::string& words, bool typing, std::string_view hint, float x,
                          float y, float across, double t) const;
  // `lines` from `y` down to `end`; what does not fit is counted in "and 3 more", unless only
  // lines past the first `told` are left out. The next line's height.
  float lines(std::span<const SheetLine> lines, float x, float y, float end, size_t n,
              size_t told) const;
  // The list's room from `top` to `bottom`. The smallest windows give the list all of it unless
  // the panel is `needed`.
  ListRoom room(float top, float bottom, bool needed) const;
  // The columns being arranged in `box`; each row's box is added to `cells`. `placed`: those the
  // list has room for.
  void columns_panel(const ge::ui::Rect& box, ListColumns& columns,
                     std::span<const PlacedColumn> placed, std::vector<ge::ui::Rect>& cells) const;
};

}  // namespace shooters_edge::menu
