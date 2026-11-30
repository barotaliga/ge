// THE CLIENT'S GAME MODULES: what each classic game built into Shooter's Edge answers for the
// shared client (the window, its effects and its pictures), so the shared client never names a
// game. One row per module SE_GAMES builds, `<id>/client/<id>_module.cpp` defining
// `<id>_client_module`; `client_modules.cpp` is written at configure time with a row for each.
// The server's rows are server/game_module.hpp, the network's net/net_module.hpp.
//
// - **A gun's flash** (`flash_ejection`): the spent cases a flash value throws, for the game whose
//   effects carry flash values (shells.hpp). A null entry: the game has none.
//
// Rows grow as the shared client's questions move onto the table (docs/goals/M60.md, slice (b)).
//
// ge:summary The client's game module table: each built game's answers for the shared client
// ge:keywords client-module module-table se_games modular-build client_modules flash-ejection
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <span>
#include <string_view>

namespace shooters_edge::client {

struct Ejection;

struct ClientModule {
  const char* id;  // "q2": the game module's id (server/game_module.hpp)
  // The cases a gun's flash value throws (`monster`: a monster's flash), null for none.
  const Ejection* (*flash_ejection)(int value, bool monster) = nullptr;
};

// The rows SE_GAMES built (written at configure time from client_modules.cpp.in).
std::span<const ClientModule* const> client_modules();
// The row of the game `id`, or null when it is not in this build.
const ClientModule* client_module(std::string_view id);

}  // namespace shooters_edge::client
