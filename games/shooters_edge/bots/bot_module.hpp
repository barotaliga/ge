// THE BOTS' MODULE TABLE: what each classic game built into Shooter's Edge answers for the shared
// bots (bot_seats.hpp's seats on a server, the dedicated server's and the listen game's), so they
// never name a game. One row a module (`games/shooters_edge/<id>/bots/<id>_module.cpp`), written
// from SE_GAMES at configure time (`bot_modules.cpp.in`), as the server's table is
// (server/game_module.hpp).
//
// - **Its rules**: which runners are its own (`runs`).
// - **Its arsenal**: the weapons, items and words its bots read (`arsenal`), and the move its maps'
//   nav is walked with (`nav_move`).
// - **Its view**: how its rules hold a seat's view (`seat_view`), so a bot's command turns with it.
//
// ge:summary The bots' module table: each built game's arsenal, nav move and seat view
// ge:keywords bot-module module-table se_games modular-build bot_module bot_modules seat_view
// ge:keywords nav_move arsenal
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooter/pmove.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::bots {

// How a module's rules hold a seat's view this frame.
struct SeatView {
  bool takes_view = true;          // the client is handed its view (false: the rules add `delta`)
  bool forced = false;             // the rules turned it this frame (a spawn spot's, a teleport's)
  const int16_t* delta = nullptr;  // the angles the rules add, in 65536ths of a turn (null: none)
};

struct BotModule {
  const char* id;  // the game module's id ("q2")
  // Whether `rules` are its own.
  bool (*runs)(const server::RulesRunner& rules);
  // The arsenal its bots read on its rules.
  const ge::shooterbots::BotArsenal& (*arsenal)(const server::RulesRunner& rules);
  // The move its maps' nav is walked with on `rules`.
  ge::shooter::MoveSettings (*nav_move)(const server::RulesRunner& rules);
  // How its rules hold `slot`'s view now.
  SeatView (*seat_view)(const server::RulesRunner& rules, int slot);
};

// Every module this build holds, in SE_GAMES's order.
std::span<const BotModule* const> bot_modules();
// The module whose rules `rules` are, or null when a program's rules play.
const BotModule* bot_module_of(const server::RulesRunner& rules);

}  // namespace shooters_edge::bots
