// THE GAME'S SERVER, WHICHEVER OF ITS TWO PROGRAMS IT PLAYS: the campaign (rtcw_dedicated.hpp) or a
// multiplayer match (rtcw_match_dedicated.hpp), chosen once, as it is made. A server asked for a
// multiplayer kind of match (`g_gametype` 5 to 8), or for a map of the multiplayer packs (their
// names begin `mp_`), or while `cr_enabled` is on for a map only another classic game has, plays a
// match; any other plays the campaign. Going from one to the other
// takes a new server: the two read other packs and speak to other clients.
//
// ge:summary Return to Castle Wolfenstein's one server game: the campaign's or a match's by its map
// ge:keywords rtcw server-game campaign-or-match sesv sv_map g_gametype rtcw_server_game
// ge:skill net
// ge:test tests/rtcw_match_dedicated_test.cpp
#pragma once

#include "server/server.hpp"

namespace shooters_edge::server {
struct RtcwGameRules;
}  // namespace shooters_edge::server

namespace shooters_edge::net {

const ge::server::ServerGame& rtcw_server_game();
// The rules of a game that one's `create` made, whichever it plays (a lab's look).
server::RtcwGameRules& rtcw_server_rules(void* game);
// Whether a server started on `config` plays a multiplayer match.
bool rtcw_is_match(const ge::server::ServerConfig& config);

}  // namespace shooters_edge::net
