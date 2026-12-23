// WHERE THE PLAYERS WERE A MOMENT AGO, in Return to Castle Wolfenstein's multiplayer, for a server
// that has rounds meet people where whoever fired saw them (`g_antilag`):
//
// - A client draws the others between two frames it was sent, and its command says when: that many
//   ms of the level's clock. Every body's place is kept each frame, half a second of them, and one
//   asked for between two frames is as far between their places.
// - A round is swept with every other body put where it was then. Whoever it meets there is hit
//   only if a line from the gun to where they are now meets them first too: nobody is hit behind
//   the wall they have since reached. Otherwise it is swept again with everyone where they are.
// - What it met is told of as it is now, so the wound is on the body and not behind it.
//
// ge:summary Lag compensation of a Return to Castle Wolfenstein match: bodies put back in time
// ge:keywords rtcw match g_antilag antilag lag-compensation rewind hitscan past-places
// ge:skill shooter net
// ge:test tests/rtcw_match_ways_test.cpp
#pragma once

#include "shooters_edge/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::server {

// Each frame, once everyone is where the players will be shown them.
void rtcw_match_past_kept(RtcwGameRules& r);
// `slot`'s body is somewhere else, or another: what is kept of it says nothing any more.
void rtcw_match_past_dropped(RtcwGameRules& r, int32_t slot);
// A round of `slot`'s from `from` to `to`, past the entity `past`.
RtcwTrace rtcw_match_round_met(RtcwGameRules& r, int32_t slot, ge::shooter::Vec3f from,
                               ge::shooter::Vec3f to, int32_t past);

}  // namespace shooters_edge::server
