// The log of a multiplayer match, for the programs that count kills and scores.
//
// While `RtcwRulesSettings::keeps_log` is on, what happens is added to `RtcwMatch::log`, a line
// each behind the match's clock (`  3:07 Kill: 1 0 17: ...`); the host takes the text and keeps it
// where its setting says. The lines are those such programs already read: a round's beginning and
// end, who connects, begins, goes and is called what, kills with the weapon's word, things picked
// up, what is said, and at the end why it ended, the sides' and everyone's scores.
//
// ge:summary Return to Castle Wolfenstein's match log: a line for each event, behind the clock
// ge:keywords rtcw match log g_log kill-line statistics match-begins match-ends score exit
// ge:skill shooter
// ge:test tests/rtcw_match_log_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

namespace shooters_edge::server {

struct RtcwGameRules;

// What stands between two rounds.
inline constexpr std::string_view kRtcwLogRule =
    "------------------------------------------------------------";

// One line of the log; nothing in single player, or while no log is kept.
void rtcw_match_logs(RtcwGameRules& r, std::string_view line);
// `victim` fell to `killer` (the world's number: nobody's doing) by `cause`.
void rtcw_match_logs_kill(RtcwGameRules& r, int32_t victim, int32_t killer, int32_t cause);
// The round ended for the reason `why`: the reason, then the scores.
void rtcw_match_logs_end(RtcwGameRules& r, std::string_view why);

}  // namespace shooters_edge::server
