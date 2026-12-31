// QUAKE III ARENA'S MAIN PAGE AFTER A GAME WAS LEFT FOR A REASON: the reason (a kick, a refusal,
// a lost connection; `com_errorMessage`, kept by the joined window as it drops) shown where the
// root's rows stand, over the emblem and under the flaming banner, until a key is pressed; then
// the reason is forgotten and the root comes back with its rows.
//
// - **When**: the main page's fill finds a reason kept and opens this screen in its place
//   (`menu_own error`).
// - **The words** (`q3_error_lines`): the reason in the proportional capitals at three quarters'
//   size, broken between words into lines no wider than 600 px (a word wider than that stands on
//   a line of its own), the first line's top 192 px down, each next 20 px lower, centred, white
//   over a black shadow 2 px down and right.
// - **The key**: any key or click.
//
// ge:summary Quake III Arena's main page with the reason the last game was left, until a key
// ge:keywords q3 error-box com_errormessage drop kicked refused main-page menu_own reason
// ge:skill ui
// ge:test tests/shooters_edge_q3_credits_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// `text` broken into the lines the box shows, each measured in `letters` at `size` screen px a
// sheet px.
std::vector<std::string> q3_error_lines(const Q3Letters& letters, float size,
                                        std::string_view text);

// The root's emblem and banner with no rows, and the lines over them.
void q3_error_draw(const Q3MenuArt& look, std::string_view text, ge::ui::DrawList& list,
                   const OwnLookFrame& frame);

// The reason kept, or "" for none.
std::string q3_error_kept(const ge::console::Console& console);

// A frame's input: false once a key or a click put the reason away (forgotten, and the main
// page asked for again through `console`).
bool q3_error_step(ge::console::Console* console, const ge::ui::MenuInput& in);

}  // namespace shooters_edge::menu
