// QUAKE III ARENA'S WAY OUT: the makers' names on a black screen once EXIT GAME? is answered YES
// (from the main page or in a level), and the game quits on the next key. The game's own screens
// are opened by `menu_own <words>`: `credits` this one, `error` the reason a game was left
// (q3_error_box.hpp), the rest the single-player report and the ladder's commands
// (q3_postgame.hpp), so the table carries one screen hook for them all.
//
// - **The names** (`q3_credits`): the makers' heading, then a heading for each trade and its
//   people under it, in the proportional capitals at three quarters' size, white, centred on the
//   640 x 480 screen from 12 px down; a heading stands 1.42 rows below the line before it, a name
//   one row, a row being the capitals' 27 px at that size, each step cut to whole px. Two closing
//   lines in the small letters, red: the addresses 1.35 rows below, the copyright a small
//   letter's height under them.
// - **The key** (`Q3CreditsScreen`): any key or click quits (`quit`), the first frame's input
//   too, since the YES that opened it was taken on the frame before.
//
// ge:summary Quake III Arena's credits on the way out, and the game's own screens by their words
// ge:keywords q3 credits exit-game quit menu_own own-screen makers names way-out
// ge:skill ui
// ge:test tests/shooters_edge_q3_credits_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/menu/own_screen.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// A heading and the lines of names under it (the first, the makers', has none).
struct Q3CreditsTrade {
  std::string_view heading;
  std::vector<std::string_view> names;
};
std::span<const Q3CreditsTrade> q3_credits();
// The two red lines under the names.
std::span<const std::string_view> q3_credits_footer();

// A line of the screen as drawn: its text, its top on the 640 x 480 screen and whether it is in
// the small red letters.
struct Q3CreditsLine {
  std::string_view text;
  float top = 0;
  bool small = false;
};
std::vector<Q3CreditsLine> q3_credits_lines();

struct Q3CreditsScreen {
  std::vector<std::string> lines;  // console lines it asked for since the last frame
};
// A frame's input; false once a key or a click asked to quit.
bool q3_credits_step(Q3CreditsScreen& s, const ge::ui::MenuInput& in);
void q3_credits_draw(const Q3MenuArt& look, ge::ui::DrawList& list, const OwnLookFrame& frame);

// The table's hook for the game's own screens: `credits` here, `error` the reason a game was left
// (q3_error_box.hpp), every other word the single-player screen's (q3_postgame_screen).
const OwnScreen& q3_own_screens();

}  // namespace shooters_edge::menu
