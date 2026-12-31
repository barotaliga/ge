// THE GAME MODULES: what each classic game built into Shooter's Edge answers for the shared code,
// so the shared code never names a game. A module is one game's folder
// (`games/shooters_edge/games/<id>/`) and one row of this table; `SE_GAMES` (cmake) picks the
// modules a build compiles, and the table holds a row for each of them and no other
// (`game_modules.cpp`, written at configure time).
//
// - **Its rules**: which maps its rules run (`takes_map`: Quake II's take a map that carries
//   brushes), which are its own game's (`own_map`: Quake III Arena's are family 46, so they go to
//   its rules first), and a runner of them made from the server's numbers (`make_rules`).
// - **Its saves**: the map a save of its rules' own game names (`save_map`), and a mission
//   pack's first map by its folder (`pack_start_map`), a save asked of its rules (`ask_load`).
// - **Its game libraries**: a mod folder's library (`find_library`) hosted as rules
//   (`library_rules`); which runners are its own (`runs`) and whether they keep a campaign.
// - **A program's rules**: Quake's row takes no map (`takes_map` false): its rules are a program
//   on the program server, which plays every map no other row takes; its `make_rules` makes that
//   server from `ModuleRules::program`, and its `runs` answers for every program's rules.
// - **What it lends** (`lends_things`): its weapons, items and armour for the other games' slots
//   under classic remix, when only its module may hold their numbers; its monsters whole
//   (`lends_monsters`) for the other games' campaigns.
// - **Not built**: `game_module` answers null, so the shared code says the game is not in this
//   build instead of running another's rules.
//
// Rows grow as the shared code's questions move onto the table (docs/goals/M60.md, slice (b)).
//
// ge:summary The game module table: each built classic game's rules answered for the shared code
// ge:keywords game-module module-table se_games modular-build game_module game_modules
// ge:keywords lent_monsters lend_monsters
// ge:keywords make_rules takes_map module-of library_rules rules_module keeps_campaign ask_load
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/manual.hpp"
#include "server/match.hpp"
#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace ge::quakec {
struct Progs;
}

namespace shooters_edge::server {

// `sv_packrules`: whether a mission pack that ships its own compiled rules (Team Arena's game
// module) plays on them rather than on our rules of its game, which are the default; read when a
// server starts and, in the window, at each map.
inline constexpr const char* kPackRulesHelp =
    "Whether a mission pack that ships its own compiled rules plays on them instead of ours.";
inline constexpr const char* kPackRulesValues =
    "0: our rules of the pack's game (the default); 1: the pack's own compiled rules";

// The numbers a server makes a module's rules from.
struct ModuleRules {
  uint32_t seed = 1;
  int max_clients = 0;            // 0: the rules' own default
  float speedjump = 0;            // pm_speedjump's default (0 off)
  bool clients_take_view = true;  // the QuakeWorld protocol's clients take the server's view
  std::string folder;             // the game folder the server starts on (a mission pack's)
  // A mod folder's own compiled rules (Quake III Arena's game module), played in place of the
  // game's own when the module's rules can host one (empty: none); its files are read through
  // `read` (false: no such file) and written under `folder`.
  std::span<const uint8_t> module;
  std::function<bool(std::string_view path, std::string& bytes)> read;
  // The program a game whose rules are a program's runs (Quake's: the packs' `progs.dat`, a mod's,
  // or our own rules as a native program); null: no rules are made. Its entity slots' limit (0:
  // the program server's own default).
  const ge::quakec::Progs* program = nullptr;
  int max_entities = 0;
};

// What a server hosts a module's game library with (`GameModule::library_rules`).
struct LibraryRules {
  std::filesystem::path library;  // the game library's file
  int max_clients = 8;
  std::string game;  // the mod's folder name ("" the base game)
  // Settings set before the game starts (a server's cfg, `+set`): the library's start reads them.
  std::vector<std::pair<std::string, std::string>> settings;
  std::span<const uint8_t> map_file;  // the map's file as read (empty: a map without one)
};

// Where a player stands, looks and how fast he goes: what a recording of his controls starts from
// (client/window/main_controls.cpp). Map units and degrees (pitch down positive).
struct PlayerPlace {
  sh::Vec3f origin, view, velocity;
  // How he stands, for whoever reads it (`NetModule::served_player`); a placing takes none of it.
  float eye = 0;  // his eye over `origin`
  float health = 0;
  bool on_ground = false, dead = false;
  int liquid = 0;  // what he is in (genres/shooter/hull.hpp's contents numbers); 0 nothing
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
  // Its game library `opt.library` hosted as rules (empty, with `error`, when it does not load).
  RulesRunner (*library_rules)(const LibraryRules& opt, std::string& error) = nullptr;
  // Whether `rules` are its own: its rules, or one of its game libraries playing.
  bool (*runs)(const RulesRunner& rules) = nullptr;
  // A save of its game asked of its `rules`, loaded at their next start; false with `error` when
  // the save is refused. Null: its rules load no saves.
  bool (*ask_load)(const RulesRunner& rules, std::span<const uint8_t> bytes,
                   const std::string& name, std::string& error) = nullptr;
  // Whether its `rules` keep a campaign from level to level (the bodies carried, the cross-level
  // state), so a level change starts the next map on them rather than on new rules.
  bool (*keeps_campaign)(const RulesRunner& rules) = nullptr;
  // Whether `map` is of its own game's family. Every module is asked this before any is asked
  // `takes_map`, so a map goes to its own game's rules when the build holds them, and to rules
  // that can run it when it does not. Null: no family is its own.
  bool (*own_map)(const MapSpec& map) = nullptr;
  // The match's phase its `rules` hold themselves (their own warm-up, countdown and scores) when no
  // lobby of ours runs it: a match hosted here then records itself and a server says its `status`
  // as every game does (client/demos/match_auto.hpp). False: its rules keep no match of their own.
  bool (*match_phase)(const RulesRunner& rules, ge::server::LobbyPhase& out) = nullptr;
  // A lobby's team for the player in `slot` (0 none, 1 red, 2 blue) put where its `rules` keep a
  // team besides the user info the lobby sets (a program's own field). Null: the user info is all.
  void (*lobby_team)(const RulesRunner& rules, int slot, int team) = nullptr;
  // Its rules' settings for the reference manual when `game` (a manual pass's first id: its own,
  // or a game it plays) is its, appended to `out` in `layer`; false when not. Null: its rules made
  // with no server describe them.
  bool (*manual)(std::string_view game, const std::string& layer,
                 std::vector<ge::console::ManualEntry>& out) = nullptr;
  // The file a mod folder's own compiled rules are ("vm/qagame.qvm"), which its rules play in
  // place of their own (`ModuleRules::module`); null: its rules host none.
  const char* mod_rules = nullptr;
  // What the game lends the others' rules under classic remix, where its numbers are its module's
  // alone (its defs are not for the shared code to read): its weapons, ammunition, armour and
  // health, in static storage. Null: it lends through profiles/remix_arsenal.hpp, or nothing.
  const ge::classic::LentThings* lends_things = nullptr;
  // The monsters it lends the others' campaigns the same way (`cr_monsters`). Null: none, or by
  // the rows the other rules hold of it (profiles/remix_monsters.hpp).
  const ge::classic::LentMonsters* lends_monsters = nullptr;
  // The player in `slot` of its `rules` stood at `at` as he stood there: no flash, no hold and
  // nobody hurt. False when he is not alive in the game, or the rules (a mod's own library) cannot.
  // Null: its rules never can.
  bool (*place_player)(const RulesRunner& rules, int slot, const PlayerPlace& at) = nullptr;
};

// Every module this build holds, in SE_GAMES's order.
std::span<const GameModule* const> game_modules();
// The module of id `id`, or null when this build has none.
const GameModule* game_module(std::string_view id);
// What the game of id `id` lends the others (`GameModule::lends_things`), or null.
const ge::classic::LentThings* lent_things(std::string_view id);
// `things` lent in game `id`'s name from now on in place of its module's own, for a lab and a test
// that stand in for a module (in static storage; null: the module's own again). Not while a server
// runs: what is worn is read as a map starts.
void lend_things(std::string_view id, const ge::classic::LentThings* things);
// The same for its monsters (`GameModule::lends_monsters`).
const ge::classic::LentMonsters* lent_monsters(std::string_view id);
void lend_monsters(std::string_view id, const ge::classic::LentMonsters* monsters);
// The module whose rules run `map` (the one whose own it is, else the first that takes it), or
// null when a program's rules run it.
const GameModule* module_for_map(const MapSpec& map);
// The module whose game library the game folder `folder` itself holds (a mod's own), the library
// into `lib`; null when it holds none.
const GameModule* folder_library(const std::string& folder, std::filesystem::path& lib);
// The module whose rules `rules` are (`runs`: Quake's for a program's rules), or null when the
// build holds no row that runs them.
const GameModule* rules_module(const RulesRunner& rules);

}  // namespace shooters_edge::server
