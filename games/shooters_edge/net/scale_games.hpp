// THE GAMES ONE SERVER PROGRAM SERVES AS PEOPLE COME (`sesv --scale`, docs/servers.md § Servers
// that start as they are needed): each game module's row (`NetModule::scale`), put together for the
// engine's scaler. A row says what its game's port is, the words that make the program serve it,
// what its TV, forwarder and proxy are started with, and how the port answers while no server of
// the game runs (`ge::server::SleepTalk`). A module with no row is not served this way.
//
// ge:summary The games `sesv --scale` serves: each game module's row put together, with the hub
// ge:keywords scale on-demand sleep scaling scale_games scale_hub server-program sesv row
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#pragma once

#include <string>

#include "server/server.hpp"

// What every connectionless packet of these games starts with; a macro, so a row's words stay one
// literal: SE_OOB "status".
#define SE_OOB "\xff\xff\xff\xff"

namespace shooters_edge::net {

// `game` with every built game's row and the hub's words: what the dedicated server's program
// hands the engine.
const ge::server::ServerGame& scaled_server_game(const ge::server::ServerGame& game);

// How our own client asks a server for its number and the native link, as one datagram, in the
// client's own words (net/native.hpp): QuakeWorld's and Quake II's, and the third generation's.
std::string native_ask_words();
std::string gen3_ask_words();
// The third generation's with the request's own word; a row still to move to gen3_ask_words.
std::string native_ask_words(const char* ask);

}  // namespace shooters_edge::net
