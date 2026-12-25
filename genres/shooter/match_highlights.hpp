// THE MOMENTS WORTH WATCHING IN A MATCH: the shooter's highlight rules over a match's kills
// (match_scan.hpp), on the engine's highlights (engine/replay/highlights.hpp: the engine scores,
// windows, merges and orders them; the rules here only say what a moment is).
//
//   `multi-kill`    one player kills two or more within `kOneShotS` (one rocket, one blast):
//                   3 a kill past the first
//   `long-shot`     a rocket kill whose rocket flew `kLongRocket` or more (or, with no rocket
//                   matched, the killer stood that far): its flight over 500 units
//   `air-kill`      a rocket or grenade kill of a player in the air, or a rail's of one a blast had
//                   thrown up; gibbed, an air gib: 2, 3 gibbed, 1 more thrown up
//   `annihilation`  the victim had `kBigStack` or more health and armour and lost it all within
//                   `kQuickS`: his stack over 100, more the quicker
//   `telefrag`      the killer teleported onto his victim (match_scan.hpp): 3
//   `streak`        one player is HOT: `kHotKills` or more, each within `kHotGapS` of the one
//                   before, no death of his own between: 1.5 a kill past two
//
// WHERE A STORY BEGINS (`Highlight::since_s`): an air kill's at the shot that threw the victim up
// (the ground he jumped from when none did), a streak's at its first kill; a replay opens
// `kStoryLeadS` before the shot. Its beats: the blast that threw him and the kill; each kill.
//
// TWO WEIGHTS a kind (`HighlightKind::replay`, `track`), because a moment worth seeing twice and a
// player worth having the camera on are not the same: an air gib is shown again even when the
// camera caught it, a hot player is followed while he is hot.
//
// Every highlight is its killer's (`subject`). A game with other moments adds rules and kinds of
// its own beside these.
//
// ge:summary The shooter's highlight rules over a match's kills: multi-kills, long rockets, air
// ge:summary gibs, annihilated stacks, telefrags, streaks; their kinds' colours and windows
// ge:keywords action-replay hot-streak launched story beats autotrack weights highlights rules
// ge:keywords multi-kill double-kill long-shot long-rocket air-kill air-gib annihilation stack
// ge:keywords streak telefrag match_kinds match_rules markers
// ge:skill shooter replay
// ge:test tests/shooter_match_scan_test.cpp
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "replay/highlights.hpp"
#include "shooter/match_scan.hpp"

namespace ge::shooter {

inline constexpr double kOneShotS = 0.2;    // kills this close are one shot's, s
inline constexpr float kLongRocket = 1000;  // a long rocket's flight, units
inline constexpr int kBigStack = 150;       // health and armour a victim had, at least
inline constexpr double kQuickS = 2;        // lost within this, s
inline constexpr int kHotKills = 3;         // a streak's kills, at least
inline constexpr double kHotGapS = 6;       // the longest wait between two of them, s
inline constexpr double kStoryLeadS = 3;    // an air kill's window opens this long before it, s
// A moment worth less than this is not shown again by itself: three hot kills, a stack gone or a
// kill of a player who had only jumped comes every twenty seconds in a 4on4, and a replay of each
// would be the match twice. An air gib, a player killed where a blast had thrown him, a double kill
// and four hot kills are worth more.
inline constexpr double kReplayLeast = 3;

using MatchRule = ge::replay::HighlightRule<MatchKill>;

// The kinds: their labels, colours, windows and scales.
const std::vector<ge::replay::HighlightKind>& match_kinds();
// The rules, in the table's order; each highlight's text names the players by `who`.
std::vector<MatchRule> match_rules(const std::function<std::string(int)>& who);
// The finished moments of `list` under `kReplayLeast` left to be asked for by hand
// (`replay_worth` 0).
void keep_big_replays(std::vector<ge::replay::Highlight>& list);

}  // namespace ge::shooter
