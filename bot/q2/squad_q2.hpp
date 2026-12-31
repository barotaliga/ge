// QUAKE II'S ROW FOR THE SQUAD (bot/squad/squad_client.hpp): a bot's seat is a Quake II client
// (games/q2/net/q2_client.hpp) reading into its own recording, its world the Quake II mirror
// (bot/q2/mirror.hpp), its nav walked by Quake II's move at the air acceleration the server states.
//
// What a Quake II server is told and read differently from QuakeWorld's:
// - THE MOVE: the view sent less the server's turn of it (its delta angles), the jump as the up
//   move (Quake II has no jump button), +use as Quake II's second button; a weapon key as `use
//   <weapon>` (a Quake II server takes a weapon by its name, never an impulse), the arsenal's
//   impulse k the weapon table's row k - 1.
// - TEAMS: a Quake II player has no team key; a team is a look (`model/skin`, the teamplay by
//   skin or model a server's `dmflags` asks for). A bot whose team names a look (`female/athena`)
//   wears it and counts everyone who wears it a friend; any other team plays deathmatch.
// - THE PRINTS: every line the payloads carried, kept in order (the client's own list stops at
// 256).
// - ON OUR SERVER the client asks for every player's frags, its arsenal and the server's feel (the
//   prediction's move); a stock server ignores the asks and the bot reads what a stock client does.
//
// ge:summary Quake II's row for the squad: the Quake II client behind a bot's seat
// ge:keywords squad-q2 q2-squad-client q2_client_start delta-angles use-weapon team-skin
// ge:keywords quake-ii sebot-q2 ask_arsenal ask_scores
// ge:skill bots net shooter
// ge:test tests/bot_q2_squad_test.cpp
#pragma once

#include "bot/squad/squad_client.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"

namespace shooters_edge::net {

// Quake II's row.
const SquadGame& squad_q2();

// The Quake II client under a squad's seat made by `squad_q2().join`, or null for another game's.
const Q2ClientEnd* q2_client_of(const SquadClient& c);

}  // namespace shooters_edge::net
