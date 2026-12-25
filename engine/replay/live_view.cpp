// Watching a live match with a way back (live_view.hpp): the asks, the three modes and the choice
// of the next replay.
//
// ge:summary The live view's step: asks, returning to live, playing behind, the next replay
// ge:keywords replay live tv live_step live_offer behind action-replay choice quiet
// ge:skill replay net
// ge:test tests/replay_live_view_test.cpp
#include "replay/live_view.hpp"

#include <algorithm>
#include <utility>

namespace ge::replay {

namespace {

// The most moments kept of what was offered and what was shown.
constexpr size_t kMostKept = 32;

double live_at(const LiveView& v, const LiveFacts& f) {
  return std::max(f.first_s, f.ended ? f.edge_s : f.edge_s - v.settings.lag_s);
}

void keep_last(std::vector<Highlight>& list) {
  if (list.size() > kMostKept) list.erase(list.begin());
}

void go_live(LiveView& v, ViewerFace& face, const LiveFacts& f, LivePlan& plan) {
  v.mode = LiveMode::live;
  face.paused = false;
  face.settings.speed = 1;
  plan.seek_s = live_at(v, f);
}

// The replay on given up or over; where it was asked from is the caller's to go back to.
void end_replay(LiveView& v, const LiveFacts& f) { v.rest_until = f.now + v.settings.rest_s; }

// True when `h` can be shown: a plan for it is in the head.
bool start_replay(LiveView& v, const Highlight& h, const LiveFacts& f, double back_to_s) {
  if (h.at_s < f.first_s) return false;
  std::vector<ReplayPart> parts = plan_replay(h, v.settings.replay, f.first_s);
  if (parts.empty()) return false;
  v.head.start(std::move(parts));
  v.on = h;
  v.back_to_s = back_to_s;
  v.mode = LiveMode::replay;
  std::erase_if(v.offered, [&](const Highlight& o) {
    return o.subject == h.subject && o.at_s >= h.from_s && o.at_s <= h.to_s;
  });
  v.shown.push_back(h);
  keep_last(v.shown);
  return true;
}

// More than half of its beats were in a replay already.
bool seen_again(const LiveView& v, const Highlight& h) {
  const auto seen = std::count_if(h.beats.begin(), h.beats.end(), [&](double beat) {
    return std::any_of(v.shown.begin(), v.shown.end(), [&](const Highlight& s) {
      return s.subject == h.subject && beat >= s.from_s && beat <= s.to_s;
    });
  });
  return seen * 2 > static_cast<std::ptrdiff_t>(h.beats.size());
}

// The best moment that may replay by itself now, or null.
const Highlight* next_replay(LiveView& v, const LiveFacts& f) {
  std::erase_if(v.offered, [&](const Highlight& h) {
    return f.playhead_s - h.at_s > v.settings.stale_s || h.score < v.settings.least_score ||
           seen_again(v, h);
  });
  const bool quiet = f.playhead_s - f.last_action_s >= v.settings.quiet_s;
  if (!v.settings.replays || f.hold || f.seeking || !quiet || f.now < v.rest_until) return nullptr;
  const Highlight* best = nullptr;
  for (const Highlight& h : v.offered) {
    if (h.to_s > f.playhead_s) continue;  // not on the screen yet
    if (best == nullptr || h.score > best->score) best = &h;
  }
  return best;
}

// The picture leaves live, or a replay, for the watcher's own hands.
void take_over(LiveView& v, const LiveFacts& f) {
  if (v.mode == LiveMode::replay) end_replay(v, f);
  v.mode = LiveMode::behind;
}

// The face's jumps folded into one seek; near enough to the newest moment it is a return to live.
void fold_jumps(LiveView& v, ViewerFace& face, const LiveFacts& f, LivePlan& plan) {
  StepFacts facts;
  facts.times = {.playhead_s = f.playhead_s, .played_s = f.edge_s, .scanned_s = f.edge_s};
  facts.highlights = f.highlights;
  facts.now = f.now;
  StepPlan step = plan_step(face, facts);
  plan.lines = std::move(step.lines);
  if (!step.seek_s) return;
  if (!f.ended && *step.seek_s >= live_at(v, f)) {
    if (v.mode != LiveMode::live) {
      if (v.mode == LiveMode::replay) end_replay(v, f);
      go_live(v, face, f, plan);
    }
    return;
  }
  take_over(v, f);
  plan.seek_s = std::max(*step.seek_s, f.first_s);
  plan.show_passed = step.show_passed;
}

void replay_by_hand(LiveView& v, ViewerFace& face, const LiveFacts& f) {
  if (!v.latest) return;
  const Highlight h = *v.latest;
  double back = -1;
  if (v.mode == LiveMode::behind) back = f.playhead_s;
  if (v.mode == LiveMode::replay) back = v.back_to_s;
  if (!start_replay(v, h, f, back)) return;
  face.paused = false;
  face.settings.speed = 1;
}

void play_behind(LiveView& v, ViewerFace& face, const LiveFacts& f, LivePlan& plan) {
  if (plan.seek_s || f.seeking) return;
  const double asked = play_seconds(face, f.wall_s);
  // The newest moments come a block at a time, so only a watcher who hurries is back at live.
  const bool hurries = !f.ended && face.settings.speed > 1;
  const double room = std::max(0.0, (hurries ? live_at(v, f) : f.edge_s) - f.playhead_s);
  if (hurries && !face.paused && asked >= room) {
    go_live(v, face, f, plan);
    plan.seek_s.reset();  // it is there already
    plan.live = true;
    return;
  }
  plan.play_s = std::min(asked, room);
}

void play_replay(LiveView& v, ViewerFace& face, const LiveFacts& f, LivePlan& plan) {
  plan.follow = v.on.subject;
  if (f.seeking) return;
  const ReplayStep step = v.head.step(f.wall_s);
  plan.seek_s = step.seek_s;
  plan.play_s = step.play_s;
  if (!step.over) return;
  end_replay(v, f);
  plan.follow = -1;
  plan.play_s = 0;
  if (v.back_to_s >= 0) {
    v.mode = LiveMode::behind;
    plan.seek_s = v.back_to_s;
  } else {
    go_live(v, face, f, plan);
    plan.live = true;
  }
}

}  // namespace

void live_offer(LiveView& view, std::span<const Highlight> moments) {
  for (const Highlight& h : moments) {
    view.offered.push_back(h);
    keep_last(view.offered);
    view.latest = h;
  }
}

LivePlan live_step(LiveView& v, ViewerFace& face, const LiveFacts& f) {
  LivePlan plan;
  const bool replay = std::exchange(face.asks.replay, false);
  // The end of a match still being played is now.
  const bool now =
      std::exchange(face.asks.live, false) || (!f.ended && std::exchange(face.asks.finish, false));
  if (now) {
    if (v.mode == LiveMode::replay) end_replay(v, f);
    face.asks = {};
    if (v.mode != LiveMode::live) go_live(v, face, f, plan);
  } else if (replay) {
    face.asks = {};
    replay_by_hand(v, face, f);
  } else {
    fold_jumps(v, face, f, plan);
  }
  if (v.mode == LiveMode::live && face.settings.speed > 1) face.settings.speed = 1;
  if (v.mode != LiveMode::behind && (face.paused || face.settings.speed != 1)) take_over(v, f);

  if (v.mode == LiveMode::live && !plan.seek_s) {
    if (const Highlight* next = next_replay(v, f)) start_replay(v, Highlight(*next), f, -1);
  }
  switch (v.mode) {
    case LiveMode::live:
      plan.live = true;
      break;
    case LiveMode::behind:
      play_behind(v, face, f, plan);
      break;
    case LiveMode::replay:
      play_replay(v, face, f, plan);
      break;
  }
  return plan;
}

double behind_live(const LiveView& view, const LiveFacts& facts) {
  if (view.mode == LiveMode::live) return 0;
  return std::max(0.0, live_at(view, facts) - facts.playhead_s);
}

}  // namespace ge::replay
