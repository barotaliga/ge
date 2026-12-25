// One step of the viewer (viewer_step.hpp): the stages that fold the asks into one seek, the seek
// held inside the recording, and the pause after a seek an intermission cut short.
//
// ge:summary One step of the viewer: the folding stages and the held seek
// ge:keywords replay viewer step plan_step fold seek
// ge:skill replay
// ge:test tests/replay_viewer_face_test.cpp
#include "replay/viewer_step.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace ge::replay {

namespace {

// One step's asks being folded into a seek.
struct Fold {
  ViewerAsks& asks;
  const StepFacts& facts;
  StepPlan& plan;
  double length_s;
  // Where a relative move starts: the seek folded so far, else the playhead.
  double from() const { return asks.seek_s >= 0 ? asks.seek_s : facts.times.playhead_s; }
  void say(StepNote what, double at_s = 0, std::string text = {}) {
    plan.lines.push_back({std::move(text), at_s, what});
  }
};

void fold_share(Fold& f) {
  const ShareAsk ask = std::exchange(f.asks.share, ShareAsk{});
  if (ask.at < 0 && ask.by == 0) return;
  if (f.facts.times.scanned_s < 0) return f.say(StepNote::share_unknown);
  if (ask.at >= 0) f.asks.seek_s = f.length_s * std::clamp(ask.at, 0.0, 1.0);
  f.asks.skip_s += f.length_s * ask.by;
}

void fold_finish(Fold& f) {
  if (!std::exchange(f.asks.finish, false)) return;
  const double target = std::ceil(f.length_s) - 2;
  const double room = f.facts.intermission ? 10 : 2;
  if (target < f.facts.times.playhead_s + room) return f.say(StepNote::near_end);
  f.asks.seek_s = target;
  f.plan.stop_at_intermission = !f.facts.intermission;
}

void fold_skip(Fold& f) {
  const double by = std::exchange(f.asks.skip_s, 0.0);
  if (by != 0) f.asks.seek_s = std::max(0.0, f.from() + by);
}

void fold_hops(Fold& f) {
  const int hops = std::exchange(f.asks.hops, 0);
  const int dir = hops < 0 ? -1 : 1;
  for (int left = hops * dir; left > 0; --left) {
    const int found = next_highlight(f.facts.highlights, f.from(), dir);
    if (found < 0) return f.say(dir < 0 ? StepNote::none_behind : StepNote::none_ahead);
    const Highlight& h = f.facts.highlights[static_cast<std::size_t>(found)];
    f.asks.seek_s = h.from_s;
    f.say(StepNote::reached, h.from_s, h.text);
  }
}

using FoldStage = void (*)(Fold&);
constexpr std::array<FoldStage, 4> kStages{fold_share, fold_finish, fold_skip, fold_hops};

}  // namespace

StepPlan plan_step(ViewerFace& face, const StepFacts& facts) {
  StepPlan plan;
  face.asks.live = face.asks.replay = face.asks.leave = false;
  Fold fold{face.asks, facts, plan, std::max(facts.times.scanned_s, facts.times.played_s)};
  for (const FoldStage stage : kStages) stage(fold);
  const double asked = std::exchange(face.asks.seek_s, -1.0);
  if (asked >= 0) {
    plan.seek_s = std::clamp(asked, 0.0, std::max(0.0, fold.length_s - 0.5));
    plan.show_passed = !face.settings.quiet_jumps;
    linger(face, facts.now);
  }
  return plan;
}

bool pause_after_seek(double asked_s, double landed_s, bool intermission) {
  return intermission && asked_s - landed_s > 0.5;
}

}  // namespace ge::replay
