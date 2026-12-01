// THE GAME MODULES: what each classic game built into Shooter's Edge answers for the shared code,
// so the shared code never names a game. A module is one game's folder
// (`games/shooters_edge/<id>/`) and one row of this table; `SE_GAMES` (cmake) picks the modules a
// build compiles, and the table holds a row for each of them and no other (`game_modules.cpp`,
// written at configure time).
//
// - **Its rules**: which maps its rules run (`takes_map`: Quake II's take a map that carries
//   brushes) and a runner of them made from the server's numbers (`make_rules`).
// - **Its saves**: the map a save of its rules' own game names (`save_map`), and a mission
//   pack's first map by its folder (`pack_start_map`).
// - **Not built**: `game_module` answers null, so the shared code says the game is not in this
//   build instead of running another's rules.
//
// Rows grow as the shared code's questions move onto the table (docs/goals/M60.md, slice (b)).
//
// ge:summary The game module table: each built classic game's rules answered for the shared code
// ge:keywords game-module module-table se_games modular-build game_module game_modules
// ge:keywords make_rules takes_map module-of
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

// The numbers a server makes a module's rules from.
struct ModuleRules {
  uint32_t seed = 1;
  int max_clients = 0;            // 0: the rules' own default
  float speedjump = 0;            // pm_speedjump's default (0 off)
  bool clients_take_view = true;  // the QuakeWorld protocol's clients take the server's view
  std::string folder;             // the game folder the server starts on (a mission pack's)
};

struct GameModule {
  const char* id;    // "q2": fs_basegame's word, the folder's name
  const char* name;  // "Quake II", as players read it
  // Whether its rules run `map` (rather than a program's).
  bool (*takes_map)(const MapSpec& map);
  // Its rules, made from the server's numbers.
  RulesRunner (*make_rules)(const ModuleRules& opt);
  // The map a save of its own rules' game names (empty with `error` when `bytes` is none it
  // reads); null: its rules keep no saves of their own.
  std::string (*save_map)(std::span<const uint8_t> bytes, std::string_view name,
                          std::string& error) = nullptr;
  // A mission pack's own first map by its game folder (empty: the game's start map); null: none.
  std::string (*pack_start_map)(const std::string& folder) = nullptr;
  // The game library of its interface a server loads for mod folder `game` under `root` (the base
  // folder `base` when the mod has none, or `game` is empty); false when neither holds one. Null:
  // it plays no game libraries.
  bool (*find_library)(const std::filesystem::path& root, const std::string& game,
                       const std::string& base, std::filesystem::path& out) = nullptr;
};

// Every module this build holds, in SE_GAMES's order.
std::span<const GameModule* const> game_modules();
// The module of id `id`, or null when this build has none.
const GameModule* game_module(std::string_view id);
// The module whose rules run `map`, or null when a program's rules run it.
const GameModule* module_for_map(const MapSpec& map);
// The module whose game library the game folder `folder` itself holds (a mod's own), the library
// into `lib`; null when it holds none.
const GameModule* folder_library(const std::string& folder, std::filesystem::path& lib);

}  // namespace shooters_edge::server
