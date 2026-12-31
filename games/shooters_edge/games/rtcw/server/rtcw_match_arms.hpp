// THE GUNS AND THE KNIFE IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein: the rounds and
// stabs a player's move fired, traced and marked. A round stops at the first body, unlike single
// player's; only what breaks lets it on. defs/rtcw_mp_shots.hpp holds the numbers.
//
// ge:summary Return to Castle Wolfenstein's multiplayer shots: rounds traced, marks, the knife
// ge:keywords rtcw match arms bullet hitscan spread knife backstab scope recoil
// ge:keywords rtcw_match_fire rtcw_match_recoil
// ge:skill shooter
// ge:test tests/rtcw_match_fight_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
struct RtcwGameRules;

// What the player's weapon does, once for each shot its move called.
void rtcw_match_fire(RtcwGameRules& r, int32_t slot);
// The view thrown by a shot through the scope, before the move of `cmd`.
void rtcw_match_recoil(RtcwGameRules& r, int32_t slot, const gc::RtcwCommand& cmd);

}  // namespace shooters_edge::server
