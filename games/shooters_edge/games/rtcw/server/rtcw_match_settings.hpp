// WHAT A MULTIPLAYER SERVER'S OPERATOR SETS: each of the game's own settings bound to the field
// the rules read (`RtcwRulesSettings`), at the default the game has.
//
// - A host that wants them hands its registry over (`net::RtcwServeConfig::settings`); a lab or a
//   test without one plays by the numbers it fills in itself.
// - What only a level's start can change (the kind of match, the waves, the lives, the charges)
//   waits for the next one: `rtcw_match_settings_start` lets it in.
// - The players are told of a change that matters to them, once a frame at most.
//
// ge:summary Return to Castle Wolfenstein's multiplayer server settings bound to the match's rules
// ge:keywords rtcw multiplayer settings cvars server g_warmup g_gametype g_redlimbotime timelimit
// ge:keywords g_maxlives g_voteflags g_friendlyfire g_noteamswitching changed-to
// ge:keywords rtcw_match_settings
// ge:skill console shooter
// ge:test tests/rtcw_match_settings_test.cpp
#pragma once

#include <string>
#include <vector>

#include "console/cvar.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

// The settings registered in `v` and bound to `set`, which must outlive the registry. A value the
// operator set before this is kept.
void rtcw_match_settings_add(ge::console::Cvars& v, RtcwRulesSettings& set);

// At a level's start: what waited for it counts from now, and a kind of match or a skill the game
// does not have goes back to its default. `told` is what the players have been told of
// (rtcw_match_settings_tell).
void rtcw_match_settings_start(ge::console::Cvars& v, std::vector<std::string>& told);

// Each frame: every player told of the settings that moved since the last time.
void rtcw_match_settings_tell(const ge::console::Cvars& v, std::vector<std::string>& told,
                              std::vector<RtcwClientText>& out);

// The settings a browser shows, as pairs added to `info`.
void rtcw_match_settings_show(const ge::console::Cvars& v, std::string& info);

}  // namespace shooters_edge::server
