// THE BOTS' MODULE TABLE: what each classic game built into Shooter's Edge answers for the shared
// bots (bot_seats.hpp's seats on a server, the dedicated server's and the listen game's), so they
// never name a game. One row a module (`games/shooters_edge/<id>/bots/<id>_module.cpp`), written
// from SE_GAMES at configure time (`bot_modules.cpp.in`), as the server's table is
// (server/game_module.hpp).
//
// - **Its rules**: which runners are its own (`runs`).
// - **Its arsenal**: the weapons, items and words its bots read (`arsenal`), and the move its maps'
//   nav is walked with (`nav_move`; none for clip hulls, Quake's, walked with the programs' move).
// - **Its view**: how its rules hold a seat's view (`seat_view`), so a bot's command turns with it.
// - **Its bots by name** (both optional): the words after `addbot` read as the game's own call
//   (`call`: Quake III Arena's roster name and skill 1 to 5), and a bot seated with the player info
//   that call made (`seat`). Without them a bot is asked for by novice, average or expert and joins
//   by its seats' name alone.
// - **Its filling** (optional): rules that keep a count of players themselves (Quake III Arena's
//   `bot_minplayers`) say whether they want bots at all (`wanted`) and ask a frame for bots more or
//   fewer (`wish`); whoever seats the bots adds and lets them go.
// - **Its own bots' brain** (optional): a game whose players expect its own bots (Quake III
//   Arena's) makes a seated bot's mind itself (`brain`) and the seats ask that mind for the bot's
//   command each frame in place of the shared fighter's; the seating stays the seats'. A module
//   that cannot make one for a bot (no bot map for the map, say) answers null and the shared
//   fighter plays it.
// - **Its bots as guests** (optional): the classic remix's `cr_bots` names a game whose own bots
//   play another game's match (Quake III Arena's on Quake's rules); that game's row makes the
//   seated bot's mind on the other game's rules (`guest`), reading its own game's files through
//   the seats' guest files.
//
// ge:summary The bots' module table: each built game's arsenal, nav move and seat view
// ge:keywords bot-module module-table se_games modular-build bot_module bot_modules seat_view
// ge:keywords nav_move arsenal bot-call addbot-words bot-wish fill-server own-brain bot-brain
// ge:keywords guest-bots cr-bots guest-files
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooterbots/aim.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::bots {

// A bot as `addbot` asked for it: the skill its aim plays at, the name it plays under (empty: the
// seats' own, `bot1`...) and the player info it joins with (empty: its name alone).
struct BotCall {
  ge::shooterbots::AimSkill skill = ge::shooterbots::AimSkill::average;
  std::string name;
  std::vector<std::pair<std::string, std::string>> info;
  // The rules hold the bot back and ask for it themselves when its time comes (`addbot`'s delay,
  // through the module's `wish`): nothing is seated now.
  bool later = false;
  // Seated now and in the world this many ms later (`addbot`'s delay where the rules hold a
  // connected bot back themselves): 0 enters at once.
  int begin_ms = 0;
};

// What a game's rules ask of the seats: bots to add (each as the words after `addbot`) and the
// slots of bots to let go.
struct BotWish {
  std::vector<std::string> add;
  std::vector<int> remove;
};

// How a module's rules hold a seat's view this frame.
struct SeatView {
  bool takes_view = true;          // the client is handed its view (false: the rules add `delta`)
  bool forced = false;             // the rules turned it this frame (a spawn spot's, a teleport's)
  const int16_t* delta = nullptr;  // the angles the rules add, in 65536ths of a turn (null: none)
};

// A game's own files where another game is played (classic remix's `cr_bots`): read by path (its
// own files over the played game's, so the played map's file reads too), and the folder its bot
// maps are kept in (empty: none kept).
struct GuestFiles {
  std::function<bool(std::string_view path, std::string& bytes)> read;
  std::string folder;
};

// A seated bot's own mind, kept by its seat.
struct BotBrain {
  virtual ~BotBrain() = default;
  // The bot's command for the next `msec` ms, its angles the whole view it wants; `turned`: the
  // view its rules turned it to this frame (a spawn spot's, a teleporter's), null when none.
  virtual ge::shooter::MoveCmd think(const server::RulesRunner& rules, int slot, int msec,
                                     const ge::shooter::Vec3f* turned) = 0;
};

struct BotModule {
  const char* id;  // the game module's id ("q2")
  // Whether `rules` are its own.
  bool (*runs)(const server::RulesRunner& rules);
  // The arsenal its bots read on its rules.
  const ge::shooterbots::BotArsenal& (*arsenal)(const server::RulesRunner& rules);
  // The move its maps' nav is walked with on `rules`, which also says its maps of brushes are
  // walked (null: its maps are clip hulls, walked with the programs' own move; a map of brushes
  // under its rules plays without bots).
  ge::shooter::MoveSettings (*nav_move)(const server::RulesRunner& rules) = nullptr;
  // How its rules hold `slot`'s view now (null: the client is handed its view).
  SeatView (*seat_view)(const server::RulesRunner& rules, int slot) = nullptr;
  // The words after `addbot` read as a bot of its own (null: novice, average or expert); false
  // with `error` when they name none or its rules take no bots now.
  bool (*call)(const server::RulesRunner& rules, std::string_view words, BotCall& out,
               std::string& error) = nullptr;
  // A bot seated in `slot` with `call`'s player info (null: connected by its name alone).
  void (*seat)(const server::RulesRunner& rules, int slot, const BotCall& call) = nullptr;
  // Whether its rules want bots seated on their own (null: never), and what they ask this frame.
  bool (*wanted)(const server::RulesRunner& rules) = nullptr;
  void (*wish)(const server::RulesRunner& rules, BotWish& out) = nullptr;
  // The mind of a bot seated in `slot` as `call` asked for it (null, or a null answer: the shared
  // fighter plays it). A null answer that says why in `refused` turns the bot away instead: its
  // seat is not taken and the asker is told that line.
  std::unique_ptr<BotBrain> (*brain)(const server::RulesRunner& rules, int slot,
                                     const BotCall& call, std::string& refused) = nullptr;
  // The mind of a bot seated in `slot` of ANOTHER game's `rules`, that game's players read by
  // `arsenal`, this game's files (and the map's) by `files`; it follows the rules from map to map
  // and may name the bot in `call` (null, or a null answer: the shared fighter plays it).
  std::unique_ptr<BotBrain> (*guest)(const server::RulesRunner& rules, int slot, BotCall& call,
                                     const ge::shooterbots::BotArsenal& arsenal,
                                     const GuestFiles& files) = nullptr;
  // What a bot asked for is told when every seat is taken, a line each (null: "The server is
  // full.").
  const char* full = nullptr;
};

// Every module this build holds, in SE_GAMES's order.
std::span<const BotModule* const> bot_modules();
// The module whose rules `rules` are, or null when none built claims them (a program's rules in a
// build without Quake's module).
const BotModule* bot_module_of(const server::RulesRunner& rules);

}  // namespace shooters_edge::bots
