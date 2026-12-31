// QUAKE III ARENA'S AWARDS AS RULES: when a player earns a medal, from what they did, so any
// game's rules or any client that sees a player's numbers can give the same medals (classic
// remix's `cr_awards q3`, client/remix/remix_voice.hpp):
//
// - **Excellent**: a kill within three seconds of the player's last (the level's start counts as
//   the last before the first);
// - **Humiliation**: a kill in close combat (the gauntlet's kind of weapon: Quake's axe);
// - **Impressive**: two hits in a row with the precise weapon (the railgun's kind); a shot through
//   two bodies is two, a miss starts over.
//
// The awards of a team game of flags (a capture, a defence, an assist) are its rules' own.
//
// THE MEDAL SHOWN. Each award earned joins a queue of ten; the first shows three seconds, fading
// over its last fifth of a second, then the next. It is drawn on Quake III Arena's 640 by 480
// field, stretched over the screen: as many medals as the player has of it in a row above the
// middle, or from ten on one medal and the count under it in the big letters.
//
// ge:summary Quake III Arena's awards as rules: excellent, humiliation, impressive
// ge:summary from kills and hits
// ge:keywords q3 awards medals excellent humiliation impressive q3_judge_kill q3_judge_precise
// ge:keywords cr_awards carnage-window accurate-count medal-shown q3_medal_frame q3_medal_layout
// ge:skill shooter
// ge:test tests/shooters_edge_remix_voice_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

#include "shooters_edge/games/q3/defs/q3_voice.hpp"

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

inline constexpr int32_t kQ3MedalShownMs = 3000, kQ3MedalFadeMs = 200;
inline constexpr int kQ3MedalsWaiting = 10;

// The medal on show and the ones waiting their turn.
struct Q3MedalShow {
  int award = -1;  // the Q3Award on show, -1 none yet
  int32_t count = 0, since_ms = 0;
  std::array<std::pair<int, int32_t>, kQ3MedalsWaiting> waiting{};  // award, its count then
  int waiting_n = 0;
};

// The awards that rose from `before` to `now` queued; the next shown at `time_ms` when the one on
// show has had its time (a clock that ran back ends it).
inline void q3_medal_frame(Q3MedalShow& s, const Q3AwardCounts& before, const Q3AwardCounts& now,
                           int32_t time_ms) {
  for (int a = 0; a < kQ3Awards; a++)
    if (now[size_t(a)] > before[size_t(a)] && s.waiting_n < kQ3MedalsWaiting)
      s.waiting[size_t(s.waiting_n++)] = {a, now[size_t(a)]};
  const int32_t shown = time_ms - s.since_ms;
  if ((s.award >= 0 && shown >= 0 && shown < kQ3MedalShownMs) || s.waiting_n == 0) return;
  s.award = s.waiting[0].first;
  s.count = s.waiting[0].second;
  s.since_ms = time_ms;
  std::move(s.waiting.begin() + 1, s.waiting.begin() + s.waiting_n, s.waiting.begin());
  s.waiting_n--;
}

// How strongly the medal on show is drawn at `time_ms`: 1, fading to 0 over its last moments.
inline float q3_medal_alpha(const Q3MedalShow& s, int32_t time_ms) {
  if (s.award < 0 || s.count <= 0) return 0;
  const int32_t left = kQ3MedalShownMs - (time_ms - s.since_ms);
  if (left <= 0 || left > kQ3MedalShownMs) return 0;
  return left >= kQ3MedalFadeMs ? 1.0F : float(left) / float(kQ3MedalFadeMs);
}

// Where a medal of which the player has `count` is drawn on the 640 by 480 field: `medals` in a
// row from `x`, `step` apart, `size` square at `top`; from ten on one medal, and the count's
// letters (`letter_w` by `letter_h`) from `count_x` at `count_y`.
struct Q3MedalLayout {
  int medals = 0;
  float x = 0, step = 48, top = 56, size = 44;
  bool count_shown = false;
  float count_x = 0, count_y = 0, letter_w = 8, letter_h = 16;
};

inline Q3MedalLayout q3_medal_layout(int count, int count_letters) {
  constexpr float kField = 640;
  Q3MedalLayout l;
  if (count <= 0) return l;
  l.medals = std::min(count, 9) == count ? count : 1;
  l.x = (kField - l.step * float(l.medals)) / 2;
  l.count_shown = count >= 10;
  l.count_x = (kField - l.letter_w * float(count_letters)) / 2;
  l.count_y = l.top + l.step;
  return l;
}

}  // namespace ge::classic
