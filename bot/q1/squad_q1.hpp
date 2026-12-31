// QUAKEWORLD'S ROW FOR THE SQUAD (bot/squad/squad_client.hpp): a bot joins a QuakeWorld server on
// the QuakeWorld network client (games/q1/net/qw_client.hpp), its world rebuilt by the client's
// mirror (bot/q1/mirror.hpp), its nav off Quake's map book and walked with Quake's move, its
// weapons read by Quake's arsenal.
//
// ge:summary QuakeWorld's row for the squad: the client a bot joins on, its mirror and tables
// ge:keywords squad-q1 squad_q1 quakeworld bot-module qw-squad-client join
// ge:skill bots net shooter
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include "bot/squad/squad_client.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"

namespace shooters_edge::net {

// QuakeWorld's row.
const SquadGame& squad_q1();

// The QuakeWorld client under a squad's seat made by `squad_q1().join` (the window's bot view
// reads its lists), or null when the seat's client is another game's.
const QwClientEnd* qw_client_of(const SquadClient& c);

}  // namespace shooters_edge::net
