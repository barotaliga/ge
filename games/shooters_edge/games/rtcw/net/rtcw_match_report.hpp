// A FINISHED ROUND TOLD: what the server core asks of a game as a match ends, for our masters and
// their player pages (docs/accounts.md) and for the description a recording of it ends with
// (docs/demo-metadata).
//
// - **When**: once, in the frame the round was decided, before its end is shown. A round broken off
//   (the map changed, the match taken back to its warmup) is not told.
// - **Who**: each player on a side, best first, then those who left the round while it was fought
//   (`left`). What one did counts from when he joined his side, as his score does.
// - **What**: the kind of match, both sides' scores and the winner the map names, each player's
//   score, deaths, kills by weapon, own and team kills and class; the objectives with who holds
//   each; of a stopwatch match, which of the two rounds.
//
// ge:summary Return to Castle Wolfenstein's match report and its part of a recording's description
// ge:keywords rtcw match-report demo_match demo-metadata kills weapons winner class left stopwatch
// ge:skill net shooter
// ge:test tests/rtcw_match_dedicated_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "net/report.hpp"
#include "replay/metadata.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace shooters_edge::net {

bool rtcw_is_a_bot(const RtcwMpServe& serve, size_t slot);
// True once a round, as it was decided.
bool rtcw_match_report(RtcwMpServe& serve, std::string_view map, ge::net::MatchReport& out);
// The game, and its mod: `mod` is the folder the server plays ("" its own game's).
void rtcw_game_told(std::string_view mod, ge::replay::metadata::Demo& demo);
// What the report has no place for, in the frame the report was made: `match` has its players in
// the report's order.
void rtcw_match_told(const RtcwMpServe& serve, std::string_view mod,
                     ge::replay::metadata::Demo& demo, ge::replay::metadata::Match& match);

}  // namespace shooters_edge::net
