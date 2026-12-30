// A RECORDING'S SCORES ON THE GAME'S OWN SCOREBOARD, for DEMOS' SPACE: the board a game draws at a
// match's end (menu/scoreboard.hpp), filled from what the library kept of the recording.
//
//   setup.board = [&](DrawList& list, const Rect& box, const RecordingFacts& f) {
//     return draw_recorded_board(list, box, art, f);  // false: the page draws its own
//   };
//
// ge:summary DEMOS' scores drawn as the game's own scoreboard, while it holds every player
// ge:keywords recorded-board demos scoreboard own-board space-opens-scores kept scores
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include "replay/library_rows.hpp"
#include "shooters_edge/menu/scoreboard.hpp"

namespace shooters_edge::menu {

Scoreboard recorded_board(const ge::replay::RecordingFacts& f);
// False with nothing drawn: the game has no board, or more played than its board has lines for.
bool draw_recorded_board(ge::ui::DrawList& list, const ge::ui::Rect& box, const ClassicArt& art,
                         const ge::replay::RecordingFacts& f);

}  // namespace shooters_edge::menu
