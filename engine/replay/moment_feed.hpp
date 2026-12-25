// THE MOMENTS OF A MATCH STILL BEING PLAYED: a game's highlight rules (highlights.hpp) kept up with
// a recording that grows (docs/replays.md § Action replays in a live match).
//
// A recording that is over is scanned once and its highlights stand. A live one is scanned as it
// comes: the game adds each event its scan reads off the newest bytes (`add`), says how far the
// recording has come (`step`), and the same rules it finds a finished match's highlights with run
// again over every event so far. So a game writes its rules once.
//
//   - `list` is every highlight found so far, for the play bar and the jump keys.
//   - `take_settled` hands out each moment ONCE, when it can no longer change: its window has been
//     received whole and its kinds' `grow_s` have passed since it (a run of kills whose next one
//     may still come). Set `grow_s` to the longest wait the rule allows between two of its events.
//     A found moment of a subject inside one already handed out is that one, not another.
//
// ge:summary The moments of a match still being played: a game's rules run again as events come,
// ge:summary each moment handed out once when it can no longer change
// ge:keywords replay live highlights moment-feed growing settled grow take_settled add step tv
// ge:skill replay
// ge:test tests/replay_moment_feed_test.cpp
#pragma once

#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "replay/highlights.hpp"

namespace ge::replay {

// The part that knows no event: the finished list, and what has been handed out.
class MomentLedger {
 public:
  // The highlights now found on a recording received up to `edge_s`; `ended`: no more will come.
  void take(std::vector<Highlight> found, std::span<const HighlightKind> kinds,
            const HighlightPolicy& policy, double edge_s, bool ended);
  const std::vector<Highlight>& list() const { return list_; }
  // The moments settled since the last call, in time order.
  std::vector<Highlight> take_settled();
  // Whether a moment found is still to be handed out.
  bool waiting() const { return waiting_; }

 private:
  bool handed_out(const Highlight& h) const;

  std::vector<Highlight> list_;
  std::vector<Highlight> given_;  // handed out, or about to be
  size_t taken_ = 0;              // of `given_`, how many a caller has
  bool waiting_ = false;
};

template <class Event>
class MomentFeed {
 public:
  MomentFeed(std::vector<HighlightKind> kinds, std::vector<HighlightRule<Event>> rules,
             HighlightPolicy policy = {})
      : kinds_(std::move(kinds)), rules_(std::move(rules)), policy_(policy) {}

  // An event read off the recording's newest part; events come in time order.
  void add(Event event) {
    events_.push_back(std::move(event));
    fresh_ = true;
  }
  // The recording is received up to `edge_s`; `ended`: the match is over and no more will come.
  void step(double edge_s, bool ended = false) {
    if (!fresh_ && !ledger_.waiting()) return;
    fresh_ = false;
    ledger_.take(run_highlight_rules<Event>(events_, rules_), kinds_, policy_, edge_s, ended);
  }
  const std::vector<Event>& events() const { return events_; }
  const std::vector<HighlightKind>& kinds() const { return kinds_; }
  const std::vector<Highlight>& list() const { return ledger_.list(); }
  std::vector<Highlight> take_settled() { return ledger_.take_settled(); }

 private:
  std::vector<HighlightKind> kinds_;
  std::vector<HighlightRule<Event>> rules_;
  HighlightPolicy policy_;
  std::vector<Event> events_;
  MomentLedger ledger_;
  bool fresh_ = false;
};

}  // namespace ge::replay
