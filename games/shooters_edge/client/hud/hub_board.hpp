// A GAME'S SCOREBOARD FOR THE HUB (engine/hub/board.hpp): the hub shows a match's scores over the
// picture of its map as the game itself would show them. A game answers with one function: the
// server's record in, its board's letters, pictures and fills out, placed on the game's own
// screen. It is the game's own board code run on that record (`GameAdapter::hub_board`), never a
// second layout, so the hub and the game cannot drift apart:
//
// - Quake's draws the board of its scores key into a list, read back (`sheet_of_list`).
// - Quake II's runs the score blocks' program its server sends (games/q2/hud/q2_score_blocks.hpp).
// - Quake III Arena's lays its board out on the 640 x 480 field (games/q3/hud/q3_scoreboard.hpp).
//
// What a record does not say is left out with its heading: a loss, the minutes of a server that
// never tells them (`says_minutes`), a head. Every sheet is cut to what stands on it (`cut_sheet`).
// A board runs for every page view: it reads no file, and takes the palette and the pictures'
// sizes from `HubBoardArt`, which the hub reads once (hub/looks.hpp).
//
// ge:summary A game's scoreboard laid out for the hub from a server's record, by its own code
// ge:keywords hub scoreboard board-sheet hub_board map-picture status-record sheet_of_list
// ge:keywords cut_sheet says_minutes board-pictures
// ge:skill net ui
// ge:test tests/shooters_edge_hub_board_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>

#include "hub/board.hpp"
#include "net/status.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// A picture a board may name, and the file of the game's packs it is.
struct HubBoardPicture {
  std::string_view name, file;
};

// What a board needs of the packs, read once.
struct HubBoardArt {
  struct Size {
    float w = 0, h = 0;
  };
  std::map<std::string, Size, std::less<>> pictures;  // those the packs hold, by name
  std::array<uint8_t, 768> palette{};                 // the game's, RGB a colour (none: black)
};

struct HubBoard {
  // The record's board; false when it has nobody to list.
  bool (*layout)(const ge::net::Status& s, const HubBoardArt& art,
                 ge::hub::BoardSheet& out) = nullptr;
  std::span<const HubBoardPicture> pictures;
  // The letters' sheet when they are not the look's own (a name in `pictures`); "" the look's.
  std::string_view letters = {};
  // The pack's file of the letters, for a game whose menus are not written in a glyph sheet: what a
  // board drawn in the menu uses (board_draw.hpp).
  std::string_view sheet = {};
};

// Whether the record tells how long anyone has played: a classic server's answer may not.
bool says_minutes(const ge::net::Status& s);

// The sheet cut to its items with `margin` units left round them, then as wide as `least` with
// them in the middle: the game's own screen, so few players' letters are no larger than there.
void cut_sheet(ge::hub::BoardSheet& s, float margin, float least = 0);

// A drawn list of plain fills, whole pictures and cells of `glyphs` as items: the cells of one row
// that stand a letter apart are one line of text (a single space between two words kept in it),
// each letter the byte it is in the sheet. `names` finds a picture's name; one without a
// name is left out.
void sheet_of_list(const ge::ui::DrawList& list, const ge::ui::Image& glyphs,
                   const std::map<const ge::ui::Image*, std::string>& names,
                   ge::hub::BoardSheet& out);

}  // namespace shooters_edge::client
