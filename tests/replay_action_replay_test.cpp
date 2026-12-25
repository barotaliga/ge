// An action replay (engine/replay/action_replay.hpp): slow round each beat, the dull stretch
// between far beats cut, a long one opened later, and the head that plays the parts.
//
// ge:summary Tests: an action replay's parts, its cuts and length, and the head that plays them
// ge:keywords test replay action-replay plan_replay slow-motion cut head
// ge:skill replay testing
// ge:test tests/replay_action_replay_test.cpp
#include <cmath>
#include <vector>

#include "check.hpp"
#include "replay/action_replay.hpp"

namespace gr = ge::replay;

namespace {

bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }

gr::Highlight moment(double from, double to, std::vector<double> beats) {
  gr::Highlight h = gr::highlight_at(beats.back(), 1, 0, "");
  h.from_s = from;
  h.to_s = to;
  h.beats = std::move(beats);
  return h;
}

constexpr gr::ReplayPolicy kHalf{.slow_rate = 0.5, .slow_lead_s = 1, .slow_hold_s = 1};

}  // namespace

TEST(a_moment_slows_round_its_beat_and_runs_true_elsewhere) {
  const auto p = gr::plan_replay(moment(10, 18, {15}), kHalf);
  CHECK(p.size() == 3);
  CHECK(p[0].from_s == 10 && p[0].to_s == 14 && p[0].rate == 1);
  CHECK(p[1].from_s == 14 && p[1].to_s == 16 && p[1].rate == 0.5);
  CHECK(p[2].from_s == 16 && p[2].to_s == 18 && p[2].rate == 1);
  CHECK(near(gr::replay_seconds(p), 10));
  // Beats close together are one slow stretch; a window that ends in one ends slow.
  const auto close = gr::plan_replay(moment(10, 16.5, {15, 16}), kHalf);
  CHECK(close.size() == 2 && close[1].from_s == 14 && close[1].to_s == 16.5);
}

TEST(far_beats_have_the_dull_stretch_cut) {
  const auto p = gr::plan_replay(moment(8, 32, {10, 30}), kHalf);
  bool gap = false;
  for (size_t i = 1; i < p.size(); i++) {
    if (p[i].from_s == p[i - 1].to_s) continue;
    gap = true;
    CHECK(p[i - 1].to_s == 11 && p[i].from_s == 28);
  }
  CHECK(gap);
}

TEST(a_long_one_keeps_its_end_and_nothing_before_the_first_moment_kept_is_asked) {
  gr::ReplayPolicy p = kHalf;
  p.most_s = 6;
  const auto parts = gr::plan_replay(moment(10, 18, {15}), p);
  CHECK(near(gr::replay_seconds(parts), 6));
  CHECK(near(parts.front().from_s, 14) && parts.back().to_s == 18);
  CHECK(gr::plan_replay(moment(10, 18, {15}), kHalf, 13).front().from_s == 13);
  CHECK(gr::plan_replay(moment(10, 18, {15}), kHalf, 20).empty());
}

TEST(the_head_plays_every_part_at_its_rate_and_cuts_once_a_gap) {
  const auto parts = gr::plan_replay(moment(8, 32, {10, 30}), kHalf);
  gr::ReplayHead head;
  head.start(parts);
  double at = -1, watched = 0;
  int cuts = 0;
  bool over = false;
  for (int i = 0; i < 10000 && !over; i++) {
    const gr::ReplayStep s = head.step(0.016);
    if (s.seek_s) {
      at = *s.seek_s;
      cuts++;
    }
    at += s.play_s;
    watched += 0.016;
    over = s.over;
    CHECK(near(at, head.at_s) || head.cut || over);
  }
  CHECK(over && cuts == 2 && near(at, 32));
  CHECK(std::fabs(watched - gr::replay_seconds(parts)) < 0.05);
}
