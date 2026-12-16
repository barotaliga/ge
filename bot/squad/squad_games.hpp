// THE GAMES A SEBOT HOLDS: every game module's row of the squad's seam (bot/squad/squad_client.hpp)
// built into this program, in SE_GAMES's order; written at configure time by bot/CMakeLists.txt, so
// a sebot built without a game cannot join its servers.
//
// ge:summary The games a sebot holds: each built bot module's squad row, by its id
// ge:keywords squad-games sebot-games se_games modular-build game-flag game-id
// ge:skill bots net
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "bot/squad/squad_client.hpp"

namespace shooters_edge::net {

// Every row this program holds (the first is the default game).
std::span<const SquadGame* const> squad_games();

// The row whose id is `id` ("q1", "q2"), or null when this program holds none.
inline const SquadGame* squad_game(std::string_view id) {
  for (const SquadGame* g : squad_games())
    if (id == g->id) return g;
  return nullptr;
}

}  // namespace shooters_edge::net
