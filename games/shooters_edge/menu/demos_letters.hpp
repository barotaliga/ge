// DEMOS OVER THE WHOLE WINDOW in a game's own letters (demos_page.hpp): one layout for every look
// whose letters stand in cells of one size. The title and the state on the first line, the search,
// SELECT FOLDER and the place under it, then the recordings down the window's height in columns
// (date, who played, score, mode, map) with the selected one's whole scoreboard beside them, or
// under them where the window is narrow; what it is and the keys at the foot. The folders' list and
// the board over the whole window are the same sheet. A look hands in its letters (`LetterKit`,
// letter_sheet.hpp) and draws nothing else but its backdrop and its own buttons.
//
// ge:summary DEMOS laid out over the whole window in cells of a game's letters, list beside board
// ge:keywords menu demos full-screen letters layout list board-beside search folders footer cells
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <vector>

#include "shooters_edge/menu/demos_page.hpp"
#include "shooters_edge/menu/letter_sheet.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::menu {

// Draws the page over a backdrop the look has drawn; `more` are the look's own buttons' boxes.
void draw_demos_letters(ge::ui::DrawList& list, DemosPage& page, const LetterKit& k, int width,
                        int height, double t, std::vector<DemosButton> more = {});

}  // namespace shooters_edge::menu
