// THE OTHER GAMES THE PLAYED ONE WEARS SOMETHING OF, for the menu's enhancing: a menu or monsters
// of another game are drawn from that game's own enhanced files, so those are made too, and made
// again when a newer version draws them better (menu/game_menu.hpp's `set_borrowed`).
//
// A game named by a setting and NOT THERE (not loaded, or not as a full game) lends nothing: the
// played game's own things stay (`remix_there`), and the console says so (`missing_games_line`).
//
// ge:summary Which other games' files classic remix has the played game wear, and those missing
// ge:keywords remix borrowed_games enhance cr_menu cr_crosshair cr_monsters borrowed auto-enhance
// ge:keywords remix_there missing_games_line missing-game invisible-monsters game-not-loaded
// ge:skill shooter classicenhance
// ge:test tests/shooters_edge_remix_borrowed_test.cpp
#pragma once

#include <cstdint>
#include <string>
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

// `s` with every part that needs a game's files emptied where `state` holds none for the game it
// names, so that the played game's own is kept: never a monster or a gun nobody can see. The
// parts that need no files (`cr_physics`, `cr_player_collision`, ours by `se`) stay, and so do
// `cr_grapple` and `cr_techs`, which ask for a folder of their own (`flag_install`).
RemixSettings remix_there(const RemixSettings& s, const RemixState& state, std::string_view played);

// Who reads the line: the player whose settings they are, the player on a server that set them,
// or whoever runs a server.
enum class MissingFor : uint8_t { own, joined, server };
// What the console says of the parts `remix_there` empties, "" when none: the game missing, the
// settings that name it, what is played instead and how to load it. A line a game.
std::string missing_games_line(const RemixSettings& s, const RemixState& state,
                               std::string_view played, MissingFor who);

}  // namespace shooters_edge::client
