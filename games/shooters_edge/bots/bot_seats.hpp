// THE BOTS IN A GAME'S SEATS, FOR EVERY CLASSIC GAME: bots a server seats itself, each played by a
// game's OWN mind (bot_module.hpp's `brain`: Quake III Arena's bots on its rules) or, under classic
// remix's `cr_bots`, by another game's own mind as a guest (`guest`). The shared bots are no seats'
// any more: they are `sebot`, a program that joins as a player (docs/sebot.md). A listen server's
// lobby (client/listen/lobby_room.hpp) and a dedicated server (Quake III's
// games/q3/net/q3_serve_bots.hpp) seat them:
//
// - `bot_seats_add` seats one in the lowest slot free on the rules, under their player limit and
//   outside the slots held elsewhere (a dedicated server's clients), its mind made by its game; a
//   game with no mind of its own and no guests named refuses, saying the bots are sebot's;
// - every map entered, the bots are connected again when the caller asks (their minds last
//   through map changes);
// - each frame a bot's packet is its mind's command and runs in the rules' frame in slot order; on
//   Quake II's own model (the view is the command's angles plus the rules' delta) the delta is
//   taken off every view it sends.
//
// Deterministic: a mind is seeded off the seats' seed and its slot by its game.
//
// ge:summary The bots in a game's seats: its own or a guest game's minds, seated, their packets
// ge:keywords bot-seats bot_seats_add bot_seats_enter bot_seats_packets seats own-brain
// ge:keywords dedicated-bots addbot bot_seats_call bot-call cr-bots guest-bots
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "server/server.hpp"
#include "shooterbots/aim.hpp"
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/bots/command_pace.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::bots {

namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

struct SeatBot {
  AimSkill skill = AimSkill::average;
  std::string name;     // its player's name on the rules
  BotCall call;         // how `addbot` asked for it (its player info seats it again a map)
  sh::MoveCmd cmds[3];  // the three newest, oldest first
  uint32_t sequence = 0;
  std::unique_ptr<BotBrain> brain;  // its game's own mind, or a guest game's
};

struct BotSeats {
  std::array<std::unique_ptr<SeatBot>, sh::kMaxClients> bots;  // by slot (null: no bot)
  uint32_t seed = 1;
  int named = 0;      // bots ever seated (their names count up)
  uint32_t held = 0;  // a bit a slot no bot may take (a dedicated server's clients)
  // Classic remix's `cr_bots`: the game whose own bots play this match as guests (bot_module.hpp's
  // `guest`; empty: the match's own) and its files over the played game's.
  std::string guest_game;
  GuestFiles guest_files;
  // A test's hook: the mind a bot gets when no game makes one (its seating, names and player info
  // tested without a game's bot files); unset, such a bot is refused.
  std::function<std::unique_ptr<BotBrain>(const sv::RulesRunner& rules, int slot)> stand_in;
};

// A room's seats readied from the server's settings: the seed.
void bot_seats_open(BotSeats& b, const ge::server::ServerConfig& config);

// How many bots are seated.
int bot_seats_count(const BotSeats& b);
// A bot of `skill` seated on `rules` in the lowest slot from 1 free on them, under their player
// limit and outside `held` and `taken` (a bit a slot): its slot, or -1 with `error` (the server
// full, the game's own bots without their files, or no mind here: the bots are sebot's).
int bot_seats_add(BotSeats& b, const sv::RulesRunner& rules, const sv::MapSpec& map, AimSkill skill,
                  uint32_t taken, std::string& error);
// The same for a bot `addbot` asked for by `call`: its name and player info, its mind made by its
// game's module row.
// (`map`, the map played, is the caller's: a mind reads the map off the rules.)
int bot_seats_add(BotSeats& b, const sv::RulesRunner& rules, const sv::MapSpec& map,
                  const BotCall& call, uint32_t taken, std::string& error);
// The words after `addbot` read for `rules`: the game module's own call when its row reads one,
// else an empty one or novice, average or expert. False with `error` when they ask for no bot.
bool bot_seats_call(const sv::RulesRunner& rules, std::string_view words, BotCall& out,
                    std::string& error);
// The highest bot's slot, or -1 when none is seated.
int bot_seats_last(const BotSeats& b);
// Bot `slot` forgotten (the caller drops its player).
void bot_seats_forget(BotSeats& b, int slot);
// Every bot connected again (new rules, or a level's start that seats its players again).
void bot_seats_connect(BotSeats& b, const sv::RulesRunner& rules);
// A map entered on `rules`: the bots connected again when `reconnect`. `gone` is emptied (no mind
// is lost to a map) and `error` left as it is; `map` is the caller's.
void bot_seats_enter(BotSeats& b, const sv::RulesRunner& rules, const sv::MapSpec& map,
                     bool reconnect, std::vector<int>& gone, std::string& error);
// Whether `rules` play a match bots may be added to: their `deathmatch` setting not 0, or, rules
// with no such setting (Quake III Arena's, a match of players in every game type), a game
// module's own.
bool bot_seats_match(const sv::RulesRunner& rules);
// Whether `rules` want bots seated on their own (a game module's count of players), and what they
// ask this frame (bot_module.hpp's `BotWish`; empty for rules that keep no count).
bool bot_seats_wanted(const sv::RulesRunner& rules);
void bot_seats_wish(const sv::RulesRunner& rules, BotWish& out);
// The bots' packets for the next frame (each one `msec` long), appended to `out` in slot order.
void bot_seats_packets(BotSeats& b, const sv::RulesRunner& rules, int msec,
                       std::vector<sh::Packet>& out);

}  // namespace shooters_edge::bots
