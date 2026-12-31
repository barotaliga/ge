// WHAT A MATCH TELLS OF ITS BIG MOMENTS (docs/porting/demos.md § Action replays and autotrack):
// a multiplayer match of Return to Castle Wolfenstein says of each death who did it and by what,
// and its missiles say what sent them. Both are put here in the words the shooter's match scan
// reads (genres/shooter/match_scan.hpp), another game's weapons (`cr_items`) by what they are and
// not by the weapon of this game whose place they take.
//
// ge:summary Return to Castle Wolfenstein's deaths and missiles in the match scan's words
// ge:keywords rtcw action-replay air-gib launch match-scan death-word rtcw_moment_word
// ge:keywords rtcw_moment_shot autotrack panzerfaust
// ge:skill shooter replay
// ge:test tests/rtcw_replays_test.cpp
#pragma once

#include <cstdint>

#include "shooter/match_scan.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"

namespace shooters_edge::client {

// The word for a multiplayer cause of death: "rl" and "gl" for what flies and bursts, "rg" for a
// slug that finishes a player thrown up, "world" for what no player did, "gun" for the rest.
const char* rtcw_moment_word(int32_t cause, const ge::classic::RtcwWorn* worn);

// What `e` is in flight; none for all but a rocket and a grenade.
ge::shooter::Launch rtcw_moment_shot(const ge::classic::RtcwEntityState& e,
                                     const ge::classic::RtcwWorn* worn);

}  // namespace shooters_edge::client
