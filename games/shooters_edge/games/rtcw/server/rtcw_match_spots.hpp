// WHERE A MULTIPLAYER MATCH'S PLAYERS APPEAR, AND WHERE THEY ARE LEFT LYING, in Return to Castle
// Wolfenstein: a side's own spots, chosen among by the objective a player wants to be near, and
// the bodies of the fallen. rtcw_match.hpp tells the rules; this is its map side.
//
// ge:summary Return to Castle Wolfenstein's multiplayer spawn choice and the bodies left lying
// ge:keywords rtcw match spawn-spot spawn-target team-spawn defender corpse body-queue body-sink
// ge:keywords rtcw_match_spot rtcw_match_lay_body
// ge:skill shooter
// ge:test tests/rtcw_match_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

// The spot a player of `team` appears at, near the objective numbered `objective` (from 1; 0: the
// server's choice). `first`: its first body on that side.
const RtcwSpot* rtcw_match_spot(RtcwGameRules& r, int32_t team, bool first, int32_t objective);
// The objectives a player may choose among, told to the clients once the level has settled.
void rtcw_match_tell_places(RtcwGameRules& r);

// The player's body left where it fell, in the oldest of the eight entities kept for that; and,
// each frame, those that fall, and those that sink away.
void rtcw_match_lay_body(RtcwGameRules& r, int slot);
void rtcw_match_bodies_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
