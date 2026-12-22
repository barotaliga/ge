// What a multiplayer match of Return to Castle Wolfenstein is at: waiting for players, counting
// down, being fought, over. A match opens by warming up (or, where players keep their sides, by
// waiting until enough are in); the count runs out into a fresh start of the same level, which is
// then fought. Nobody is hurt and nothing is scored before that. Each change is a restart the
// server makes; what the match is at lives in `RtcwRounds`, which a restart keeps.
//
// ge:summary Return to Castle Wolfenstein's match stages: waiting, the warmup's count, the fight
// ge:keywords rtcw match warmup countdown gamestate waiting-for-players start_match reset_match
// ge:keywords swap_teams map_restart RtcwStage
// ge:skill shooter
// ge:test tests/rtcw_match_stage_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/rtcw/server/rtcw_match.hpp"

namespace shooters_edge::server {

// A level starts (again): the stage the restart was for, and the texts that say so.
void rtcw_match_stage_opens(RtcwGameRules& r);
// The server starts the level again for `next`; false when the match cannot go there from here.
bool rtcw_match_ask_restart(RtcwGameRules& r, RtcwStage next);
// Whether blows and lives count (always in single player).
bool rtcw_match_fought(const RtcwGameRules& r);
void rtcw_match_stage_frame(RtcwGameRules& r);
// A line of the server's console: map_restart, start_match, reset_match or swap_teams. False when
// it is another.
bool rtcw_match_ordered(RtcwGameRules& r, const std::vector<std::string_view>& words);

}  // namespace shooters_edge::server
