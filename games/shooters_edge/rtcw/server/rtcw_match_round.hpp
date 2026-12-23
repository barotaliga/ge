// The end of a multiplayer round: by the clock, by the map's script, or because a side has no lives
// left.
//
// - **The clock** (`RtcwRound::limit_minutes`) runs from the level's start. As it runs out the
//   capture-and-hold mode's winner is the side that held flags longer; the map's `game_manager`
//   hears `timelimit_hit`, and the round ends. A map that has named no winner yet (-1) plays on.
// - **A side whose every player has spent its lives** loses, with at least two players in the
// match.
// - **The end shown.** From the next frame all see the map from the winner's camera (the place of
//   class `info_player_intermission` with spawnflag 1 for the Axis, 2 for the Allies) and hold
//   still; everyone is told the scores. Ten seconds later the round is over (`RtcwRound::over`) and
//   the server starts the next one.
// - **The stopwatch**: a match of two rounds (`RtcwRounds`). The second is as long as the attackers
//   took in the first, or as long as the first when they failed.
//
// THE SCOREBOARD is a line a client asks for with `score`: for each player, by score with those who
// watch last, its slot, score, ping, minutes in, 0, its powers, its class (0 for the other side)
// and its lives left (-2: none, and waiting).
//
// ge:summary Return to Castle Wolfenstein's round end: time limit, lives spent, intermission,
// ge:summary scores
// ge:keywords rtcw match round timelimit intermission stopwatch scoreboard scores team-eliminated
// ge:skill shooter
// ge:test tests/rtcw_match_round_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpot;

// The round is lost and won: its end is shown from the next frame on.
// `why` is the match's log's word for it.
void rtcw_match_end_round(RtcwGameRules& r, std::string_view why = "Match over.");
// Whether the end is being shown.
bool rtcw_match_at_end(const RtcwGameRules& r);
// The player in `slot` set before the end's camera.
// Where the map is looked at from by those who watch while it is fought: the camera that is
// neither side's, else the end's; null when the map has none.
const RtcwSpot* rtcw_match_view(const RtcwGameRules& r);
void rtcw_match_show_end(RtcwGameRules& r, int32_t slot);
// The players in the order the scoreboard lists them.
std::vector<int> rtcw_match_ranks(const RtcwGameRules& r);
void rtcw_match_tell_scores(RtcwGameRules& r, int32_t slot);
void rtcw_match_round_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
