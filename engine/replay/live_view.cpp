// Action replays over a live match or a recording, and a live match's way back (live_view.hpp): the
// asks, the three modes and the choice of the next replay.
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
  v.mode = LiveMode::home;
  face.paused = false;
  face.settings.speed = 1;
  plan.seek_s = live_at(v, f);
}

// The replay on given up or over; where it was asked from is the caller's to go back to.
void end_replay(LiveView& v, const LiveFacts& f) { v.rest_until = f.now + v.settings.rest_s; }

// True when `h` can be shown: a plan for it is in the head.
bool start_replay(LiveView& v, const Highlight& h, const LiveFacts& f, double back_to_s,
                  bool by_hand) {
  if (h.at_s < f.first_s) return false;
  std::vector<ReplayPart> parts = plan_replay(h, v.settings.replay, f.first_s);
  if (parts.empty()) return false;
  v.head.start(std::move(parts));
  v.on = h;
  v.back_to_s = back_to_s;
  v.by_hand = by_hand;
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

bool may_replay(const LiveView& v, const LiveFacts& f) {
  return v.settings.replays && !f.hold && !f.seeking && f.now >= v.rest_until;
}

bool quiet_now(const LiveView& v, const LiveFacts& f) {
  return f.playhead_s - f.last_action_s >= v.settings.quiet_s;
}

// The one of `list` worth most to replay that `fits`, or null.
template <class Fits>
const Highlight* worth_most(std::span<const Highlight> list, Fits fits) {
  const Highlight* best = nullptr;
  for (const Highlight& h : list) {
    if (!(h.replay_worth > 0) || !fits(h)) continue;
    if (best == nullptr || h.replay_worth > best->replay_worth) best = &h;
  }
  return best;
}

// The best moment of a live match that may replay by itself now, or null.
const Highlight* next_live(LiveView& v, const LiveFacts& f) {
  std::erase_if(v.offered, [&](const Highlight& h) {
    return f.playhead_s - h.at_s > v.settings.stale_s || seen_again(v, h);
  });
  if (!may_replay(v, f) || !quiet_now(v, f)) return nullptr;
  // One whose window is not over on the screen yet waits.
  return worth_most(v.offered, [&](const Highlight& h) { return h.to_s <= f.playhead_s; });
}

// The best moment of a recording that may replay by itself now, or null: played through since the
// last jump.
const Highlight* next_recorded(const LiveView& v, const LiveFacts& f) {
  const bool quiet = quiet_now(v, f);
  return worth_most(f.highlights, [&](const Highlight& h) {
    const double since = f.playhead_s - h.to_s;
    const bool played = since >= 0 && h.at_s >= v.played_from_s;
    return played && since <= v.settings.stale_s && (quiet || since >= v.settings.patience_s) &&
           !seen_again(v, h);
  });
}

// Whether a moment still to come on the live picture is worth more than showing `on` again.
bool better_live(const LiveView& v, const LiveFacts& f, const Highlight& on) {
  if (f.ended) return false;
  return std::any_of(f.highlights.begin(), f.highlights.end(), [&](const Highlight& h) {
    return h.at_s > live_at(v, f) && std::max(h.replay_worth, h.track_worth) >= on.replay_worth;
  });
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
    if (v.mode != LiveMode::home) {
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
  if (start_replay(v, h, f, back, true)) face.paused = false;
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
    plan.home = true;
    return;
  }
  plan.play_s = std::min(asked, room);
}

// One frame of the replay on; true when it is over.
bool play_replay(LiveView& v, const ViewerFace& face, const LiveFacts& f, LivePlan& plan) {
  plan.follow = v.on.subject;
  if (f.seeking) return false;
  const ReplayStep step = v.head.step(play_seconds(face, f.wall_s));
  plan.seek_s = step.seek_s;
  plan.play_s = step.play_s;
  return step.over;
}

// The live match's replay over, skipped or cut short: back to where it was asked from.
void leave_live_replay(LiveView& v, ViewerFace& face, const LiveFacts& f, LivePlan& plan) {
  end_replay(v, f);
  plan.follow = -1;
  plan.play_s = 0;
  if (v.back_to_s >= 0) {
    v.mode = LiveMode::behind;
    plan.seek_s = v.back_to_s;
  } else {
    go_live(v, face, f, plan);
    plan.home = true;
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
  const bool leave = std::exchange(face.asks.leave, false);
  // The end of a match still being played is now.
  const bool now =
      std::exchange(face.asks.live, false) || (!f.ended && std::exchange(face.asks.finish, false));
  if (now) {
    if (v.mode == LiveMode::replay) end_replay(v, f);
    face.asks = {};
    if (v.mode != LiveMode::home) go_live(v, face, f, plan);
  } else if (replay) {
    face.asks = {};
    replay_by_hand(v, face, f);
  } else {
    fold_jumps(v, face, f, plan);
  }
  if (v.mode == LiveMode::home && face.settings.speed > 1) face.settings.speed = 1;
  if (v.mode == LiveMode::home && (face.paused || face.settings.speed != 1)) take_over(v, f);

  if (v.mode == LiveMode::home && !plan.seek_s) {
    const Highlight* next = next_live(v, f);
    if (next != nullptr && !better_live(v, f, *next)) {
      start_replay(v, Highlight(*next), f, -1, false);
    }
  }
  if (v.mode == LiveMode::replay && (leave || (!v.by_hand && better_live(v, f, v.on)))) {
    leave_live_replay(v, face, f, plan);
    return plan;
  }
  switch (v.mode) {
    case LiveMode::home:
      plan.home = true;
      break;
    case LiveMode::behind:
      play_behind(v, face, f, plan);
      break;
    case LiveMode::replay:
      if (play_replay(v, face, f, plan)) leave_live_replay(v, face, f, plan);
      break;
  }
  return plan;
}

LivePlan recording_step(LiveView& v, ViewerFace& face, const LiveFacts& f) {
  LivePlan plan;
  const ViewerAsks& a = face.asks;
  const bool jump = a.seek_s >= 0 || a.skip_s != 0 || a.hops != 0 || a.finish || a.share.at >= 0 ||
                    a.share.by != 0;
  const bool leave = std::exchange(face.asks.leave, false);
  const bool again = std::exchange(face.asks.replay, false);
  if (v.mode != LiveMode::replay) {
    // A picture that moved by more than play can move it was put there by a jump.
    const double moved = f.playhead_s - v.played_to_s;
    if (v.played_to_s < 0 || moved < 0 || moved > 1 + f.wall_s * face.settings.speed) {
      v.played_from_s = f.playhead_s;
    }
    v.played_to_s = f.playhead_s;
    const auto over = [&](const Highlight& h) { return h.at_s <= f.playhead_s; };
    const auto last = std::find_if(f.highlights.rbegin(), f.highlights.rend(), over);
    v.latest = last == f.highlights.rend() ? std::nullopt : std::optional<Highlight>(*last);
    const bool as_played = !face.paused && face.settings.speed == 1;
    if (again && v.latest) {
      if (start_replay(v, Highlight(*v.latest), f, f.playhead_s, true)) face.paused = false;
    } else if (!jump && as_played && may_replay(v, f)) {
      if (const Highlight* next = next_recorded(v, f)) {
        start_replay(v, Highlight(*next), f, f.playhead_s, false);
      }
    }
  } else if (jump) {  // the game's own step takes it from here
    end_replay(v, f);
    v.mode = LiveMode::home;
    v.played_to_s = -1;
  }
  if (v.mode != LiveMode::replay) {
    plan.home = true;
    return plan;
  }
  if (!leave && !play_replay(v, face, f, plan)) return plan;
  end_replay(v, f);
  v.mode = LiveMode::home;
  v.played_to_s = v.back_to_s;  // the match goes on where it stopped
  plan = {};
  plan.seek_s = v.back_to_s;
  return plan;
}

double behind_live(const LiveView& view, const LiveFacts& facts) {
  if (view.mode == LiveMode::home) return 0;
  return std::max(0.0, live_at(view, facts) - facts.playhead_s);
}

}  // namespace ge::replay
