// THE OTHER GAMES THE PLAYED ONE WEARS SOMETHING OF, for the menu's enhancing: a menu or monsters
// of another game are drawn from that game's own enhanced files, so those are made too, and made
// again when a newer version draws them better (menu/game_menu.hpp's `set_borrowed`).
//
// ge:summary Which other games' files classic remix has the played game wear, and whether on screen
// ge:keywords remix borrowed_games enhance cr_menu cr_crosshair cr_monsters borrowed auto-enhance
// ge:skill shooter classicenhance
// ge:test tests/shooters_edge_remix_borrowed_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace shooters_edge::client {

// The games `s` takes a part of while `played` is played and the remix stands as `state`, each
// once, the one with something on the screen first; none while the remix is off. `things` for a
// game that lends more than the menu, the crosshair, the blood on the view or the awards; `map` for
// the one whose map is played (`map_from`, LoadedMap::from_game; "" the played game's own map).
std::vector<menu::BorrowedGame> borrowed_games(const RemixSettings& s, const RemixState& state,
                                               std::string_view played,
                                               std::string_view map_from = {});

}  // namespace shooters_edge::client
