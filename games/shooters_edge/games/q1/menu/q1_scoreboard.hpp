// QUAKE'S SCOREBOARD (porting/shooters-edge/scoreboard.md), its `ClassicBoard` (scoreboard.hpp,
// reached through Quake's classic pages): drawn on the classic 320 x 200 screen (scaled by a whole
// number and centred, classic_view.hpp) in the pack's own pictures and glyph sheet
// (classic_art.hpp). No background: the view shows through.
//
// - THE PLAYERS' BOARD: the `ranking` picture centred at the top (y 0); at y 24 the header
//   `ping pl time frags name` (with teams, `ping pl time frags team name`), at y 32 a rule under
//   each word; then a row a player from y 40, 10 px apart (8 px once the rows reach the bottom:
//   the large game, kept for the session in `BoardView`): the ping in four characters, the loss in
//   three (the sheet's second set over 25%), the minutes on the server in four, the colour box
//   (40 x 8: the top colour over the bottom, each the palette's index colour x 16 + 8, the colour
//   clamped to 0..13) with the frags in three characters inside it and gold brackets round the
//   player's own, then the team's four characters and the name. A spectator's row is its ping,
//   `(spectator)` and its name; the original draws the loss under the word, so it is there only in
//   the classic look (`BoardView::as_made`), and a ping of 0 too: elsewhere it means
//   that nobody told it. The left edge is x 16, or x 4 with teams.
// - THE TEAMS' BOARD (teamplay on, dead): the picture, the header `low/avg/high team total
//   players` from x 36, a row a team (its pings' lowest, mean and highest, its name, its frags,
//   its players; the player's own bracketed), a blank line, then the players' board with teams.
// - THE SCOREBAR: the status bar's place taken by the wad's `scorebar` strip with `Time :` and
//   the map's minutes and seconds at (184, 180).
//
// ge:summary Quake's scoreboard: the players' and teams' boards, the scorebar, the spectator strip
// ge:keywords q1 scoreboard ranking frags ping packet-loss team teamplay spectator colour-box
// ge:keywords topcolor bottomcolor large-game scorebar 320x200 q1_board
// ge:skill ui
// ge:test tests/shooters_edge_scoreboard_test.cpp
#pragma once

#include "shooters_edge/menu/scoreboard.hpp"

namespace shooters_edge::menu {

// The boards of the scores key at one unit a classic px from (0, 0), as many rows as there are
// players (no row is left out and none closes up): the teams' over the players' with teamplay.
void q1_board_whole(ge::ui::DrawList& dl, const ClassicArt& art, const Scoreboard& b);

// Quake's board, for its classic pages (q1_menu_look.hpp).
const ClassicBoard& q1_board();

}  // namespace shooters_edge::menu
