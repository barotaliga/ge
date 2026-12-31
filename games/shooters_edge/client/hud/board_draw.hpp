// A GAME'S SCOREBOARD FROM A SERVER'S RECORD, IN A MENU: the board the game lays out for the hub
// (hub_board.hpp) drawn in a box of the window, with the letters and pictures of the packs loaded.
// JOIN A GAME shows it over a server's map (SPACE), so the list, the hub and the game show one
// board.
//
// ge:summary Draws a game's scoreboard laid out from a server's record into a box of the menu
// ge:keywords scoreboard server-preview board-sheet draw_board read_board_pack join-a-game
// ge:skill ui classic
// ge:test tests/shooters_edge_board_draw_test.cpp
#pragma once

#include <map>
#include <string>

#include "hub/board.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/hud/hub_board.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

// What a game's board takes of its packs, read once a game; it must outlive the lists drawn.
struct BoardPack {
  const HubBoard* board = nullptr;  // null: the game has none
  HubBoardArt art;
  std::map<std::string, ge::ui::Image, std::less<>> pictures;
  ge::ui::Image letters;  // the 16 x 16 sheet of its words
};

// `glyphs`: the menu's own sheet, for a game whose board names none (empty: none).
BoardPack read_board_pack(const GameAdapter& adapter, const SearchPath& files,
                          const ge::ui::Image& glyphs);

// The board of `s` in the middle of `box`, as large as fits with its shape kept; `shade` darkens
// the box it stands on. False, and nothing drawn, when the game has no board or the record nobody
// to list.
bool draw_board(ge::ui::DrawList& list, const BoardPack& pack, const ge::net::Status& s,
                const ge::ui::Rect& box, float shade = 0.5f);

}  // namespace shooters_edge::client
