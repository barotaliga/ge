// AN ACTION REPLAY: one moment of a match (highlights.hpp) shown again as television does it
// (docs/replays.md § Action replays in a live match). It opens where the moment's story began, runs
// at the match's own pace, slows down round each of its beats (a kill, a launch), and skips the
// dull stretch between two beats far apart, so a run of kills is a chain of kills.
//
// THE PLAN is a list of parts, each a stretch of the recording at one rate; a part that does not
// start where the last one ended is a cut. A plan longer to watch than `most_s` loses its start
// and keeps its end. The same moment and policy always give the same plan. `ReplayHead` plays a
// plan: it is handed the app's seconds and answers how far to play and where to cut to.
//
// ge:summary An action replay: a moment cut into parts, slowed round its beats, and played
// ge:keywords replay action-replay instant-replay slow-motion beats parts plan_replay cut
// ge:keywords replay_seconds replay-head television tv moment
// ge:skill replay
// ge:test tests/replay_action_replay_test.cpp
#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "replay/highlights.hpp"

namespace ge::replay {

struct ReplayPolicy {
  double slow_rate = 0.35;   // the pace round a beat
  double slow_lead_s = 0.6;  // slow from this long before a beat, s of the recording
  double slow_hold_s = 0.5;  // to this long after it
  double gap_s = 5;          // beats further apart than this have the stretch between them cut
  double cut_lead_s = 2;     // what is kept of it before the later beat
  double cut_hold_s = 1;     // and after the earlier one
  double most_s = 20;        // the longest replay, s of watching; 0: no limit
};

struct ReplayPart {
  double from_s = 0, to_s = 0;  // the recording's
  double rate = 1;
};

// `moment` (a finished highlight) as parts in time order, none before `first_s`, the recording's
// first moment kept. Empty when nothing of it is kept.
std::vector<ReplayPart> plan_replay(const Highlight& moment, const ReplayPolicy& policy,
                                    double first_s = 0);
// How long the parts take to watch.
double replay_seconds(const std::vector<ReplayPart>& parts);

// One frame of a replay: a cut to make first, then how much to play, s of the recording.
struct ReplayStep {
  std::optional<double> seek_s;
  double play_s = 0;
  bool over = false;
};

struct ReplayHead {
  std::vector<ReplayPart> parts;
  size_t part = 0;
  double at_s = 0;  // the playhead
  bool cut = true;  // the next step opens with a cut to `at_s`

  void start(std::vector<ReplayPart> plan);
  // `wall_s` of the app's clock on. A frame that reaches a cut stops at it; the next one cuts.
  ReplayStep step(double wall_s);
};

}  // namespace ge::replay
