// THE GAME MODULES ON THE NETWORK: what each classic game built into Shooter's Edge answers for
// the shared network code (the dedicated server, the TV node, the status queries), as
// server/game_module.hpp is for the rules. `SE_GAMES` (cmake) picks the modules; the table holds a
// row for each one with a network side (`net_modules.cpp`, written at configure time). Quake and
// QuakeWorld are the shared code's own and have no row.
//
// - **Its dedicated server**: the server game a module's own protocol serves (`server_game`), so
//   `sesv +set fs_basegame <id>` runs it, and the reference manual's pass for it.
// - **Its TV node**: `setv +set fs_basegame <id>` relays the module's own protocol's server, or
//   plays one of its recordings round and round (`tv_open`), behind four calls.
// - **Not built**: `net_module` answers null, and the program says the game is not in this build.
//
// ge:summary The game modules' network side: each built classic game's own dedicated server
// ge:keywords game-module net-module module-table se_games modular-build net_module
// ge:keywords server-game fs_basegame dedicated-server manual-pass
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "server/server.hpp"

namespace shooters_edge::net {

// What a TV node is opened with: the face's socket, the server it watches (or a recording it
// plays), the names and passwords, and how far behind it plays.
struct TvOpen {
  ge::net::Address bind;  // the face's address; port 0: the module's own `tv_port`
  bool has_server = false;
  ge::net::Address server;
  std::string name, password, server_password;
  double delay_s = 7;
  std::string demo;  // a recording's name, played instead of a server ("" none)
  std::vector<uint8_t> demo_bytes;
};

// A module's open TV node, behind its calls: a step (new log lines appended to `log`), its status
// line, and its close (which frees it).
struct ModuleTv {
  void* node = nullptr;
  void (*update)(void* node, int64_t now_us, std::vector<std::string>& log) = nullptr;
  std::string (*status)(const void* node) = nullptr;
  void (*close)(void* node) = nullptr;
};

struct NetModule {
  const char* id;    // "q2": fs_basegame's word
  const char* name;  // "Quake II", as players read it
  // Its own protocol's server game, which the dedicated server runs.
  const ge::server::ServerGame& (*server_game)();
  int tv_port;  // its TV face's port when none is given
  // Its TV node opened into `out` with the line it says on starting (`said`); false with what
  // failed (`error`) and what to do (`next`).
  bool (*tv_open)(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
                  std::string& next);
};

// Every module with a network side this build holds, in SE_GAMES's order.
std::span<const NetModule* const> net_modules();
// The module of id `id`, or null when this build has none.
const NetModule* net_module(std::string_view id);

}  // namespace shooters_edge::net
