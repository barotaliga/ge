// QUAKE III ARENA'S CONNECTING SCREEN: while a server is joined and before the level's own loading
// picture (q3_loading.hpp), the screen is the menus' backdrop (black, the emblem over it) with
// lines in the packs' proportional capitals, a shadow 2 px down and right, white:
//
// - `Loading <map>` at full size centred at the top once the server named the level;
// - `Connecting to <server>` at three quarters' size, centred, 64 px down;
// - the step, centred at 128: `Awaiting challenge...<n>` and `Awaiting connection...<n>` with the
//   requests sent so far, then `Awaiting gamestate...`;
// - while a file comes down instead of the step: `Downloading:`, `Estimated time left:` and
//   `Transfer rate:` at the left (8 px in; 128, 160 and 224 down), and beside them, past the
//   longest by 16 px, the shared download's words (client/join/download_words.hpp): the file with
//   its share, the time left, the bytes come and the rate.
//
// ge:summary Quake III Arena's connecting screen: connecting, the steps and a download's progress
// ge:keywords q3 connect connecting-screen connecting-to awaiting-challenge awaiting-connection
// ge:keywords awaiting-gamestate downloading estimated-time-left transfer-rate copied
// ge:keywords q3_connect_lines draw_q3_connect
// ge:skill ui net
// ge:test tests/shooters_edge_q3_connect_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/client/join/join_shown.hpp"
#include "shooters_edge/games/q3/client/q3_loading.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// A line of the screen on the 640 by 480 field: where it stands and how large.
struct Q3ConnectLine {
  enum class Place : uint8_t {
    centre,  // centred on the field's middle
    label,   // a download's label at the left
    value,   // past the longest label
  };
  std::string text;
  Place place = Place::centre;
  float y = 0;
  float size = 0.75f;  // of the capitals' height
};
std::vector<Q3ConnectLine> q3_connect_lines(const JoinShown& shown);

// The screen for `shown` over a `width` by `height` window; false: the files lack the menus'
// capitals, nothing drawn.
bool draw_q3_connect(ge::ui::DrawList& dl, Q3Loading& loading, const Q3HudArt& art,
                     const JoinShown& shown, int width, int height);

}  // namespace shooters_edge::client
