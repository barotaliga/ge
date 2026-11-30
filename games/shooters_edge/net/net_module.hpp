// THE GAME MODULES ON THE NETWORK: what each classic game built into Shooter's Edge answers for
// the shared network code (the dedicated server, the TV node, the status queries), as
// server/game_module.hpp is for the rules. `SE_GAMES` (cmake) picks the modules; the table holds a
// row for each one with a network side (`net_modules.cpp`, written at configure time). Quake and
// QuakeWorld are the shared code's own and have no row.
//
// - **Its dedicated server**: the server game a module's own protocol serves (`server_game`), so
//   `sesv +set fs_basegame <id>` runs it, and the reference manual's pass for it.
// - **Not built**: `net_module` answers null, and the program says the game is not in this build.
//
// ge:summary The game modules' network side: each built classic game's own dedicated server
// ge:keywords game-module net-module module-table se_games modular-build net_module
// ge:keywords server-game fs_basegame dedicated-server manual-pass
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "server/server.hpp"

namespace shooters_edge::net {

struct NetModule {
  const char* id;    // "q2": fs_basegame's word
  const char* name;  // "Quake II", as players read it
  // Its own protocol's server game, which the dedicated server runs.
  const ge::server::ServerGame& (*server_game)();
};

// Every module with a network side this build holds, in SE_GAMES's order.
std::span<const NetModule* const> net_modules();
// The module of id `id`, or null when this build has none.
const NetModule* net_module(std::string_view id);

}  // namespace shooters_edge::net
