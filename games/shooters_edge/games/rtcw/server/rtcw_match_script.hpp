// What a multiplayer map's script says of the match: its objectives and their state, how often each
// side comes back, how long the round lasts, who wins it and when it is over.
//
// THE MAP DECIDES A MATCH, not the rules: `maps/<map>.script` (the checkpoint modes'
// `maps/<map>_cp.script`) holds a block for each thing with a script name. The `game_manager` is
// told of all that happens to an objective (`RtcwMatch::calls`) and answers with the `wm_`
// commands. The campaign's host runs the scripts (rtcw_campaign_host.hpp) and leaves those commands
// in `RtcwCampaign::orders`; they are carried out here, in the order they came:
// - words for the players, kept as config texts: the map's description, its picture, how many
//   objectives it has, each one's long and short line for either side, its picture and who holds it
//   (-1 neither, 0 the Axis, 1 the Allies);
// - the round's: the seconds between a side's waves, the minutes it lasts, who defends, who wins if
//   it ended now, a line for everyone, and its end. The server's own waves and minutes
//   (`RtcwRulesSettings::own_wave_s`, `own_time_limit`) win over the map's;
// - `remove`: the thing whose script says it leaves the level. This is how one map holds both
//   modes' things.
// Once the end is shown, only the round's lengths and the texts it would show next still change.
// An order that makes no sense is left out, and the console says why.
//
// ge:summary Return to Castle Wolfenstein's match by map script: objectives, winner, waves, round
// ge:keywords rtcw match map-script game_manager wm_ objective winner defender round-limit remove
// ge:skill shooter
// ge:test tests/rtcw_match_script_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace shooters_edge::server {

struct RtcwGameRules;

// The script file a match of `game_type` on `map` reads.
std::string rtcw_match_script_file(std::string_view map, int32_t game_type);

// The scripts have had their `spawn`: what they ordered is done before anyone is in.
void rtcw_match_script_starts(RtcwGameRules& r);
// The scripts told of what happened since the last frame, run on, and their orders carried out.
void rtcw_match_script_frame(RtcwGameRules& r);

// Who wins as the map has it: 0 the Axis, 1 the Allies, -1 nobody yet.
int32_t rtcw_match_winner(const RtcwGameRules& r);
void rtcw_match_set_winner(RtcwGameRules& r, int32_t side);
// Who defends: 0 the Axis, 1 the Allies.
int32_t rtcw_match_defender(const RtcwGameRules& r);

}  // namespace shooters_edge::server
