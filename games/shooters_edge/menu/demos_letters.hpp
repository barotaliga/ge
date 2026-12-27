// DEMOS OVER THE WHOLE WINDOW in a game's own letters (demos_page.hpp): one layout for every look
// whose letters stand in cells of one size. The title and the state on the first line, the search,
// SELECT FOLDER and the place under it, then the recordings down the window's height in columns
// (date, who played, score, mode, map) with the selected one's whole scoreboard beside them, or
// under them where the window is narrow; what it is and the keys at the foot. The folders' list and
// the board over the whole window are the same sheet. A look hands in its letters (`DemosLetters`)
// and draws nothing else but its backdrop and its own buttons.
//
// ge:summary DEMOS laid out over the whole window in cells of a game's letters, list beside board
// ge:keywords menu demos full-screen letters layout list board-beside search folders footer cells
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/demos_page.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::menu {

// How a word is written: a label (the look's quieter set), a value, one lit, one faded.
enum class DemosInk : uint8_t { label, value, lit, faded };

struct DemosLetters {
  float w = 8, h = 8, pitch = 10;  // a letter's cell and a line's height, px
  float title_h = 20;              // the title's height, px
  // The foot left to the look's own buttons, px: the words keep `foot_side` clear of both edges,
  // or, in a window too narrow for that, stand `foot_h` higher.
  float foot_side = 0, foot_h = 0;
  bool centred = false;  // the foot's words about the middle, else from the left
  std::string caret;     // after the words typed, blinking

  std::function<std::string(std::string_view)> plain;  // a text in letters the look can write
  std::function<void(std::string_view, float x, float y, DemosInk)> text;
  std::function<void(std::string_view, float x, float y)> title;
  std::function<void(const ge::ui::Rect& row, float x)> mark;  // the selected row, its words at `x`
};

// Draws the page over a backdrop the look has drawn; `more` are the look's own buttons' boxes.
void draw_demos_letters(ge::ui::DrawList& list, DemosPage& page, const DemosLetters& k, int width,
                        int height, double t, std::vector<DemosButton> more = {});

}  // namespace shooters_edge::menu
