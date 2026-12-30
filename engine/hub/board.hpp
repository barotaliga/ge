// THE SCORES OVER THE MAP'S PICTURE (docs/hub.md § The scores on a card): a match's scoreboard as a
// list of letters, pictures and fills placed in the game's own screen units, drawn by the page over
// the still. A game says what its scoreboard shows and where (`HubStills::board`); it draws
// nothing, so a name stays text that can be found, copied and read aloud, and the letters are sharp
// at any size. A game with a skin and no board of its own gets the plain one (`plain_board`): the
// teams' totals, a line, a row a player (ping, frags on his colour, team, name), who is watching.
//
// THE SHEET is as wide as the columns need and as tall as the rows need: the page scales it to the
// picture's width, and the picture grows with it, so a full server's rows are never cut. An item
// that cannot be drawn (no size, a picture the skin lacks) is left out.
//
// ge:summary A match's scoreboard over the map's picture, placed as the game places it
// ge:keywords hub scoreboard board-sheet board-item overlay map-still team-totals ping frags
// ge:keywords plain_board board_html match_picture card-height in-game-scores container-units
// ge:skill net ui
// ge:test tests/hub_board_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "hub/spec.hpp"
#include "net/status.hpp"

namespace ge::hub {

struct GameSkin;
class Stills;

// One thing on the sheet. Places and sizes are in the sheet's units, y down.
struct BoardItem {
  enum class Kind : uint8_t { letters, picture, fill };
  Kind kind = Kind::letters;
  float x = 0, y = 0;     // its top left
  float w = 8, h = 8;     // letters: one cell, `w` the whole step to the next; else its size
  std::string text;       // letters: the bytes as the wire has them; a picture: its name
                          // (`GameSkin::pictures`)
  std::string sheet;      // letters: the picture that is their 16 x 16 sheet, when the scoreboard's
                          // letters are not the skin's (of the same kind: both tinted, or neither)
  bool alt = false;       // letters: in the sheet's second set
  bool coloured = false;  // letters of a tinted sheet: in `rgb`, not the page's ink
  bool shadow = false;    // letters: a black shadow an eighth of a cell down and right
  uint32_t rgb = 0;       // 0xRRGGBB: a fill's colour, `coloured` letters' colour
  float alpha = 1;
};

struct BoardSheet {
  int width = 320, height = 200;
  std::vector<BoardItem> items;  // drawn in order
};

// The board of a game that gives none: rows of its letters, eight units a cell.
BoardSheet plain_board(const HubSpec& spec, const net::Status& s);

// `s`'s scores as the game lays them out (`spec.stills.board`), else the plain board, as the HTML
// that goes over the picture. "" when nobody plays (a map with no scores to show).
// `least_players`: never lower than the game's board for that many players in two teams with
// somebody watching, however many play (nobody too), so a page's cards are as high as each other.
std::string board_html(const HubSpec& spec, const net::Status& s, std::string_view game,
                       const GameSkin& skin, int least_players = 0);

// The scores beside a picture that plays (the Watch and Play here pages): the game's own board on
// the page's panel, with no map behind it; a plain table where the game has no look. In the element
// `live-score`; every player's name in the board says whose it is (`data-p`, his raw name in hex),
// so the page can mark the one the picture follows.
std::string side_scores(const HubSpec& spec, const net::Status& s, std::string_view game,
                        const GameSkin* skin);

// THE MATCH AS THE GAME SHOWS IT: the picture of `s`'s map (its still once made, else its hue) with
// the map's name, `word` at the right (the clock, "final") and the scores over it (board_html).
// `skin` null: the map's name and `word` alone.
std::string match_picture(const HubSpec& spec, const Stills* stills, const net::Status& s,
                          std::string_view game, const GameSkin* skin, const std::string& word,
                          int least_players = 0);

}  // namespace ge::hub
