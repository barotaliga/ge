// LAG COMPENSATION IN A RETURN TO CASTLE WOLFENSTEIN MATCH (`g_antilag`, `sv_antilag` in every
// game's words; off unless set): rounds meet people where whoever fired saw them. The history, the
// moved bodies and the second sweep are every shooter's (genres/shooter/antilag.hpp); this is what
// the match hands in:
//
// - **The bodies**: whoever plays, lives and is in the level, a client's slot each. One given a new
//   body has no past from before it.
// - **The moment**: a command says which ms of the level's clock its player's screen was drawn at.
//   A round goes back to exactly that, half a second at the most.
// - **The line** to where somebody is now ends at his origin, and the first thing on it has
//   to be him: another player in the way is cover too.
// - What a round met is told of where the body is now, so the wound is on it and not behind it.
//
// ge:summary Lag compensation of a Return to Castle Wolfenstein match: its bodies, moment and line
// ge:keywords rtcw match g_antilag sv_antilag antilag lag-compensation rewind hitscan past-places
// ge:skill shooter net
// ge:test tests/rtcw_match_ways_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::server {

// Each frame, once everyone is where the players will be shown them.
void rtcw_match_past_kept(RtcwGameRules& r);
// `slot`'s body is somewhere else, or another: what is kept of it says nothing any more.
void rtcw_match_past_dropped(RtcwGameRules& r, int32_t slot);
// A round of `slot`'s from `from` to `to`, past the entity `past`.
RtcwTrace rtcw_match_round_met(RtcwGameRules& r, int32_t slot, ge::shooter::Vec3f from,
                               ge::shooter::Vec3f to, int32_t past);

}  // namespace shooters_edge::server
