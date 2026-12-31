// QUAKE III ARENA'S BOTS ON THE DEDICATED SERVER: the shared bots (bots/bot_seats.hpp) seated in
// the served match (q3_serve.hpp) as players of the server's own, beside the clients that came over
// the network:
//
// - the bots play through rules borrowed over the served match (games/q3/server/q3_server.hpp's
//   `q3_borrowed_server`): they read its pool as on the window's server and their commands are
//   handed to the match before each pass's frames, a command every 13 ms of the server's clock;
// - a bot holds its slot on the server end (`Q3ServerEnd::bots`), so no client is given it;
// - every level and restart the served match starts lets the bots in again (`Q3Serve::rejoin`),
//   their nav built again for a new map;
// - what the rules tell the players the bots hear first (`Q3Serve::bots_hear`): their leader's
//   orders, a mate's voice line, a player's chat;
// - `addbot <name> [skill 1-5] [team] [delay] [altname]` reads the roster as the window's server
//   does, `bot_minplayers` adds and lets go bots every ten seconds of the level, `kick` and
//   `clientkick` drop a bot as a client, and `status` lists them;
// - a browser's status ask lists them by name at a ping of 0, and each command a bot hands in runs
//   as a client's does and is kept for the broadcast and recordings (`Q3ServeBots::commands`).
//
// Only the server's own rules seat bots this way; a mod's own compiled rules keep their own.
//
// ge:summary Quake III Arena's bots on the dedicated server: seated in the served match's slots
// ge:keywords q3 dedicated-bots addbot bot_minplayers serve-bots borrowed-rules kick-bot
// ge:keywords q3_serve_bots_open q3_serve_bots_add q3_serve_bots_before q3_serve_bots_after
// ge:skill bots net shooter
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "replay/commands.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/games/q3/server/q3_bot_roster.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace ge::console {
class Cvars;
}

namespace shooters_edge::net {

struct Q3Serve;

struct Q3ServeBots {
  server::RulesRunner rules;  // borrowed over the served match
  bots::BotSeats seats;
  server::MapSpec map;            // the level the bots' nav is built for
  int64_t last_us = -1;           // the clock at the last pass
  int64_t residual_us = 0;        // clock passed that no bot command has filled yet
  std::vector<std::string> said;  // lines for the server's console
  // The bots' commands the match ran in the last pass, kept as the clients' are
  // (`Q3Serve::commands`), for the broadcast and recordings; the owner empties it each pass.
  std::vector<ge::replay::PlayerCommand> commands;
};

// The bots made ready on `serve` (opened, its match made): their settings read from `settings`
// (the server's console, bound to the match's settings), the roster from `read`; the bot maps
// built from map files kept under `folder`, the game's own folder on disk (empty: none kept).
void q3_serve_bots_open(Q3ServeBots& b, Q3Serve& serve, const ge::console::Cvars& settings,
                        std::function<bool(std::string_view path, std::string& bytes)> read,
                        server::Q3FileList list = {}, std::string folder = {});
// `addbot`'s words after the word: the bot seated in the served match, or false with why in a
// player's words.
bool q3_serve_bots_add(Q3ServeBots& b, Q3Serve& serve, std::string_view words, std::string& why);
// Bot `slot` let go; false when no bot sits there.
bool q3_serve_bots_drop(Q3ServeBots& b, Q3Serve& serve, int slot);
// The seated bot whose name (colours set aside, any case) is `name`, or -1.
int q3_serve_bots_named(const Q3ServeBots& b, const Q3Serve& serve, std::string_view name);
// The roster, a line a bot (`botlist`).
std::vector<std::string> q3_serve_bots_list(const Q3ServeBots& b);
// Before the server's pass at `now_us`: the bots' commands for the time passed handed in.
void q3_serve_bots_before(Q3ServeBots& b, Q3Serve& serve, int64_t now_us);
// After it: the pool read again, and the bots `bot_minplayers` asks for added or let go.
void q3_serve_bots_after(Q3ServeBots& b, Q3Serve& serve);

}  // namespace shooters_edge::net
