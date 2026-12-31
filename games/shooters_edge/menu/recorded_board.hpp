// A RECORDING'S SCORES ON THE GAME'S OWN SCOREBOARD, for DEMOS' SPACE: the board a game draws at a
// match's end (menu/scoreboard.hpp), filled from what the library kept of the recording.
//
//   setup.named_board = [&](DrawList& list, const Rect& box, const RecordingFacts& f, int lit,
//                           std::vector<RecordingName>& names) {
//     return draw_recorded_board(list, box, art, f, lit, names);  // false: the page draws its own
//   };
//
// The player under the pointer is lit, and each name's box is told, so a click on one watches the
// match through his eyes.
//
// ge:summary DEMOS' scores drawn as the game's own scoreboard, while it holds every player
// ge:keywords recorded-board demos scoreboard own-board space-opens-scores click-a-name
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <vector>

#include "replay/library_rows.hpp"
#include "replay/recordings_page.hpp"
#include "shooters_edge/menu/scoreboard.hpp"

namespace shooters_edge::menu {

Scoreboard recorded_board(const ge::replay::RecordingFacts& f);
// False with nothing drawn: the game has no board, or more played than its board has lines for.
bool draw_recorded_board(ge::ui::DrawList& list, const ge::ui::Rect& box, const ClassicArt& art,
                         const ge::replay::RecordingFacts& f, int lit,
                         std::vector<ge::replay::RecordingName>& names);

}  // namespace shooters_edge::menu
