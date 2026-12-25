// AUTOTRACK, for any shooter's multiview recording: the camera following the hottest player on its
// own, cut by cut, worked out once over the whole match before it is shown, so a cut can land
// before a fight rather than after it. A game's reader samples the match every `every_s` and
// hands each player's state (`TrackPlayer`): playing, alive, his team, his KIT (what he holds
// rated by the game: armour, weapons, powerups, frags) and a powerup he has just taken that cuts
// at once (the game's word for it); the kills are the match scan's (match_scan.hpp).
//
// THE RATING, each sample, for each player alive (the dead are no candidates):
//   hot = kit + streak_weight x streak + recent_weight x recent + moment
// - streak: his enemy kills since his last death; recent: his enemy kills from `window_s` before
//   now to `lookahead_s` after it (the plan reads ahead: the whole match is known);
// - moment: the pull of the match's own moments on him (match_highlights.hpp by way of
//   `replay::track_pull`: a hot streak under way or about to begin most of all, each kind by its
//   `track` weight), `moment_weight` a point: added to the rating of whoever's moment it is, from
//   `lookahead_s` before it opens to its end;
// - a teammate killed, a suicide or a death to the world adds nothing.
//
// THE CUTS: the first at the first sample with anyone alive, to the hottest. Then, in order:
// - the tracked player died `deathwait_s` ago or more (or left): to the hottest alive, no margin;
// - a challenger is hotter by the larger of `margin` and `margin_share` of the tracked player's
//   rating, and the tracked player has been on screen `dwell_s`: to him;
// - at once, the dwell waived but the margin kept, when the challenger has just taken a powerup
//   that cuts, has a moment pulling on him, or just made a kill that lifts his recent kills to 2
//   or more;
// never two cuts within `gap_s`; a tie keeps the tracked player, then the lowest slot. With
// `lockteam`, only the first pick's team.
//
// A MATCH STILL BEING PLAYED: `known` hands the planner the kills and moments found so far before
// each `sample`, and the caller samples as far behind the newest frame as it wants the look ahead
// to reach; `plan` is what has been cut so far.
//
// A pure function of the samples, the kills, the moments and the settings: the same plan every run.
//
// ge:summary Autotrack's planner: the hottest player's cuts over a match, by kit and streaks
// ge:keywords autotrack moments track_pull live hottest-player streak kill-streak camera-cuts
// ge:keywords follow-player rating dwell margin deathwait lookahead lockteam autotrack_at
// ge:keywords track_player
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_autotrack_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/highlights.hpp"
#include "shooter/match_scan.hpp"

namespace ge::shooter {

struct AutotrackSettings {
  double every_s = 0.5;
  double streak_weight = 150, recent_weight = 200, moment_weight = 250;
  double window_s = 15, lookahead_s = 3;
  double margin = 200, margin_share = 0.15;
  double dwell_s = 4, deathwait_s = 2, gap_s = 1;
  bool lockteam = false;
};

struct AutotrackCut {
  double t = 0;  // on the match's timeline, s
  int slot = -1;
  std::string why;  // "start", "death", "hotter", "kills", "moment", or the powerup's word
  double hot = 0;   // his rating then
};

struct AutotrackPlan {
  std::vector<AutotrackCut> cuts;  // in time order
  int64_t samples = 0;
  double length_s = 0;
};

// A player at one sample, as the game reads him.
struct TrackPlayer {
  bool playing = false, alive = false;
  std::string team;            // "": none
  double kit = 0;              // the game's rating of what he holds, his frags in it
  const char* took = nullptr;  // a powerup just taken that cuts at once (its word), or none
};

class AutotrackPlanner {
 public:
  // `kills` and `moments` (finished highlights) stay the caller's while the planner runs.
  AutotrackPlanner(const AutotrackSettings& set, std::span<const MatchKill> kills,
                   std::span<const ge::replay::Highlight> moments = {});
  // What is known now, in place of what the planner was given before.
  void known(std::span<const MatchKill> kills, std::span<const ge::replay::Highlight> moments);
  // One sample at `at`, every slot's state.
  void sample(double at, const std::array<TrackPlayer, kMatchSlots>& players);
  // The plan, its length set.
  AutotrackPlan finish(double length_s);
  const AutotrackPlan& plan() const { return out_; }

 private:
  AutotrackSettings set_;
  std::span<const MatchKill> scan_;
  std::span<const ge::replay::Highlight> moments_;
  std::array<std::vector<double>, kMatchSlots> kills_, deaths_;
  AutotrackPlan out_;
  std::array<double, kMatchSlots> hot_{};
  int tracked_ = -1;
  double on_since_ = 0, last_cut_ = -1e9, dead_since_ = -1;
  std::string team_;  // the locked team
};

// The slot the plan tracks at `t` (-1 before its first cut).
int autotrack_at(const AutotrackPlan& plan, double t);

}  // namespace ge::shooter
