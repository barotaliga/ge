// THE HUB'S SHARPER LETTERS AND PICTURES (engine/hub/spec.hpp's `HubStills::fine_skin`): what a
// game's pages are written and drawn with, made larger the way the game itself makes it (classic
// enhance), so a name on a page is as sharp as in the window:
//
// - THE LETTERS are traced at once, in a moment, from the plain look's own sheet; every sheet of
//   letters a board draws with them.
// - THE PICTURES (a scoreboard's, the banner) come from the cache the game keeps on this machine,
//   filled by the hub's enhancer (enhancer.hpp), which this sets off for the game: the hub asks for
//   every game it shows as it starts.
//
// The plain look is served until then, and for whatever cannot be made. Nothing here waits.
//
// ge:summary The hub's pages given the upscaled letters and pictures there are, the rest set off
// ge:keywords hub fine_skin enhance background letters scoreboard-pictures banner classicenhance
// ge:keywords upscaled cache hub_fine_skin
// ge:skill net classicenhance
// ge:test tests/shooters_edge_hub_fine_test.cpp
#pragma once

#include <string_view>

#include "hub/skin.hpp"
#include "shooters_edge/client/hub_board.hpp"

namespace shooters_edge::hub {

// `skin`, `game`'s plain look, made sharper by all that is ready now. False when nothing is.
// `more`: something is still being made, so ask again.
bool hub_fine_skin(std::string_view content, std::string_view game, ge::hub::GameSkin& skin,
                   bool& more);

// Whether `board`'s picture `name` is a sheet of letters, by the board's word or its file's name: a
// panel can be as large as a sheet, so its size does not tell.
bool is_letters(const client::HubBoard& board, std::string_view name);

}  // namespace shooters_edge::hub
