// THE GAME'S MULTIPLAYER SERVERS IN THE SERVER LIST: what the engine's list (net/server_list.hpp)
// asks a server of this game and its master, and how their answers read.
//
// - **A server** is asked `getstatus`. Its info text gives the name, the map, the seats, whether a
//   password is wanted, and `g_gametype` the kind of match: 5 `objective`, 6 `stopwatch`,
//   7 `checkpoint`, 8 `capture-hold`. The game's own folder is told as no folder at all.
// - **A master** is asked `getservers 60 empty full`: servers of the multiplayer program's
//   protocol, those with nobody in and those with no seat left too. It answers in one or more
//   datagrams of six-byte addresses.
// - **The list's own filters** (`rtcw_list_filters`), beside those every game has: friendly fire,
//   limited lives, tournament (sides that hold once the match is on) and lag compensation, each
//   the setting the game has for it. A server says the first two and the last in its status and
//   the third (`tourney`) in its short answer alone; one that is silent about a word has it off.
// - The campaign is one player's: it is served to its own window and stands on no list.
//
// ge:summary Return to Castle Wolfenstein's multiplayer servers asked for the engine's server list
// ge:keywords rtcw server-list server-browser getstatus getservers master rtcw_query lan-ports
// ge:keywords rtcw_plays
// ge:keywords list-filters friendly-fire maxlives tourney antilag ui_browsershowfriendlyfire
// ge:skill net shooter
// ge:test tests/rtcw_list_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "net/server_list.hpp"
#include "serverlist/server_browser.hpp"
#include "shooters_edge/net/server_asks.hpp"

namespace ge::console {
class Cvars;
}  // namespace ge::console

namespace shooters_edge::net {

// A server takes the first of these ports that is free; a LAN is searched on all of them.
inline constexpr uint16_t kRtcwPorts[2] = {27960, 27963};
inline constexpr uint16_t kRtcwMasterPort = 27950;

ge::net::ServerQuery rtcw_query();
// Whether an answer it reads is of this game's server, by the protocol it says: the other games of
// this generation answer in the same form.
Plays rtcw_plays(const ge::net::ServerInfo& info);

// In the order the page shows them and the keys 1 to 4 press them.
std::vector<ge::serverlist::GameFilter> rtcw_list_filters();
// Their settings, kept with the player's own.
void add_rtcw_list_cvars(ge::console::Cvars& v);

}  // namespace shooters_edge::net
