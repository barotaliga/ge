// QUAKE III ARENA'S AWARDS AS RULES: when a player earns a medal, from what they did, so any
// game's rules or any client that sees a player's numbers can give the same medals (classic
// remix's `cr_awards q3`, client/remix_voice.hpp):
//
// - **Excellent**: a kill within three seconds of the player's last (the level's start counts as
//   the last before the first);
// - **Humiliation**: a kill in close combat (the gauntlet's kind of weapon: Quake's axe);
// - **Impressive**: two hits in a row with the precise weapon (the railgun's kind); a shot through
//   two bodies is two, a miss starts over.
//
// The awards of a team game of flags (a capture, a defence, an assist) are its rules' own.
//
// ge:summary Quake III Arena's awards as rules: excellent, humiliation, impressive
// ge:summary from kills and hits
// ge:keywords q3 awards medals excellent humiliation impressive q3_judge_kill q3_judge_precise
// ge:keywords cr_awards carnage-window accurate-count
// ge:skill shooter
// ge:test tests/shooters_edge_remix_voice_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/q3/defs/q3_voice.hpp"

namespace ge::classic {

inline constexpr int32_t kQ3CarnageMs = 3000;  // two kills this near are excellent

// What the judge keeps of one player.
struct Q3AwardJudge {
  int32_t last_kill_ms = 0;  // the level's clock at the last kill (0: the level's start)
  int32_t accurate = 0;      // precise hits in a row not yet rewarded
};

inline void q3_give(Q3AwardCounts& counts, Q3Award a) { counts[size_t(a)]++; }

// A kill at `time_ms` on the level's clock; `melee` when the weapon was a close-combat one.
inline void q3_judge_kill(Q3AwardJudge& j, int32_t time_ms, bool melee, Q3AwardCounts& counts) {
  if (melee) q3_give(counts, Q3Award::humiliation);
  const int32_t since = time_ms - j.last_kill_ms;
  j.last_kill_ms = time_ms;
  if (since < kQ3CarnageMs) q3_give(counts, Q3Award::excellent);
}

// A shot of the precise weapon that hit `hits` bodies (0: a miss).
inline void q3_judge_precise(Q3AwardJudge& j, int hits, Q3AwardCounts& counts) {
  if (hits <= 0) {
    j.accurate = 0;
    return;
  }
  j.accurate += hits;
  if (j.accurate < 2) return;
  j.accurate -= 2;
  q3_give(counts, Q3Award::impressive);
}

}  // namespace ge::classic
