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
//   longest by 16 px, the file with its share (`maps.pk3 (40%)`), the time left (`estimating`
//   until 4 KB came over a whole second; `<n> sec`, `<m> min <n> sec`, `<h> hr <m> min`), the
//   bytes come (`(400 KB of 1.20 MB copied)`, without `of` while the size is untold) and the rate
//   (`25 KB/Sec`, none while it is 0).
//
// Sizes are told in whole bytes and KB, and in MB and GB with two decimals, each unit from just
// above the one before (1024 bytes are still `1024 bytes`).
//
// ge:summary Quake III Arena's connecting screen: connecting, the steps and a download's progress
// ge:keywords q3 connect connecting-screen connecting-to awaiting-challenge awaiting-connection
// ge:keywords awaiting-gamestate downloading estimated-time-left transfer-rate copied
// ge:keywords q3_connect_lines draw_q3_connect q3_readable_size q3_time_left
// ge:skill ui net
// ge:test tests/shooters_edge_q3_connect_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/client/join_shown.hpp"
#include "shooters_edge/q3/client/q3_loading.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// A byte count as the screen tells it: `512 bytes`, `400 KB`, `1.20 MB`, `2.05 GB`.
std::string q3_readable_size(int64_t bytes);
// Whole seconds as the screen tells them: `42 sec`, `3 min 5 sec`, `2 hr 10 min`.
std::string q3_time_left(int64_t seconds);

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
