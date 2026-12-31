// QUAKE III ARENA'S ROW FOR THE SQUAD (bot/squad/squad_client.hpp): a bot's seat is a Quake III
// Arena client end (games/q3/net/q3_net_client.hpp) on the bot's own socket, its world the Quake
// III mirror (bot/q3/mirror.hpp), its nav walked by the game's own ground and air. These are the
// shared bots joining a Quake III Arena server as players; the game's own bots (`addbot` on its
// server) are another thing and stay in the game.
//
// What a Quake III Arena server is told and read differently from QuakeWorld's:
// - THE MOVE: one a client tick, made for the server time the newest snapshot has reached by the
//   bot's own clock (never earlier than the last); the view sent less the turn the server holds for
//   the player (its delta angles); the axes on the game's -127..127, the jump as the up move, fire
//   and +use as the game's buttons, and anything held as its "any key" (which brings a dead player
//   back). A weapon key is the weapon the next moves name, when it is carried (the game's own hand,
//   games/q3/defs/q3_hand.hpp), as a player's keys are.
// - TEAMS: a team game's side is asked for once in the level (`team red`, `team blue`); in a game
//   without sides every player is a foe, the bot's own squad too. A player's side is his info's.
// - THE PRINTS: the server's `print`, `chat` and `tchat` lines, colours and name marks taken out; a
//   team line reads `(name): words`, as every game's squad reads one.
// - THE SCOREBOARD is asked for every few seconds (`score`, as a player glancing at it), so the
//   bots know everyone's frags; between answers only their own is new.
//
// ge:summary Quake III Arena's row for the squad: the Quake III Arena client behind a bot's seat
// ge:keywords squad-q3 q3-squad-client q3_client_move server-time delta-angles weapon-hand
// ge:keywords quake-iii-arena sebot-q3 tchat scoreboard team-red team-blue any-key
// ge:skill bots net shooter
// ge:test tests/bot_q3_squad_test.cpp
#pragma once

#include <string>

#include "bot/squad/squad_client.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"

namespace shooters_edge::net {

// Quake III Arena's row.
const SquadGame& squad_q3();

// The Quake III Arena client end under a squad's seat made by `squad_q3().join`, or null for
// another game's.
const Q3ClientEnd* q3_client_of(const SquadClient& c);

// A line the server said, as a squad reads it: colours and name marks out, a team line as
// `(name): words`, the place it names left out. "" for a command that says nothing.
std::string q3_squad_line(const std::string& command);

}  // namespace shooters_edge::net
