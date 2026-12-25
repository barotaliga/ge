// Watching a live match with a way back (engine/replay/live_view.hpp): a toy broadcast that comes a
// second at a time, watched through pause, rewind, slow motion and back to live, and through
// replays that start by themselves in a quiet moment, one at a time, and give way to the watcher.
//
// ge:summary Tests: a live match paused, rewound and returned to live; automatic action replays
// ge:keywords test replay live live_step rewind pause back-to-live action-replay quiet
// ge:skill replay testing
// ge:test tests/replay_live_view_test.cpp
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "replay/live_view.hpp"

namespace gr = ge::replay;

namespace {

constexpr double kFrame = 1.0 / 60;
constexpr uint16_t kSpace = 44, kLeft = 80, kUp = 82, kDown = 81, kB = 5, kR = 21;

// A game's half in a few lines: the match goes on, the picture does what the plan says.
struct Toy {
  gr::LiveView view;
  gr::ViewerFace face;
  double now = 100, playhead = 98, action = -1;
  bool hold = false, ended = false;
  gr::LivePlan plan;

  double edge() const { return std::floor(now); }
  gr::LiveFacts facts() const {
    gr::LiveFacts f;
    f.now = now;
    f.wall_s = kFrame;
    f.edge_s = edge();
    f.playhead_s = playhead;
    f.last_action_s = action;
    f.hold = hold;
    f.ended = ended;
    return f;
  }
  void frame() {
    if (!ended) now += kFrame;
    plan = gr::live_step(view, face, facts());
    if (plan.seek_s) playhead = *plan.seek_s;
    playhead = plan.live ? std::max(playhead, now - 2) : playhead + plan.play_s;
  }
  void run(double s) {
    for (int i = 0; i < static_cast<int>(s / kFrame); i++) frame();
  }
  void press(uint16_t key) { CHECK(gr::press_live_key(face, key, edge(), now)); }
  bool in(gr::LiveMode m) const { return view.mode == m; }
};

gr::Highlight kill(double at, double score = 1, int who = 3) {
  gr::Highlight h = gr::highlight_at(at, 1, who, "air gib");
  h.kinds = {"air_gib"};
  h.from_s = at - 4;
  h.to_s = at + 1;
  h.beats = {at};
  h.score = score;
  return h;
}

void offer(Toy& t, const gr::Highlight& h) { gr::live_offer(t.view, {&h, 1}); }

}  // namespace

TEST(a_pause_holds_the_picture_and_b_brings_live_back) {
  Toy t;
  t.run(1);
  CHECK(t.in(gr::LiveMode::live) && t.plan.live);
  const double at = t.playhead;
  t.press(kSpace);
  t.run(10);
  CHECK(t.in(gr::LiveMode::behind) && t.playhead == at);
  CHECK(std::fabs(gr::behind_live(t.view, t.facts()) - 10) < 1.1);
  t.press(kSpace);
  t.run(5);  // plays on from there, still behind
  CHECK(t.in(gr::LiveMode::behind) && std::fabs(t.playhead - at - 5) < 0.1);
  t.press(kB);
  t.frame();
  CHECK(t.in(gr::LiveMode::live) && !t.face.paused && t.now - t.playhead <= 3);
}

TEST(a_skip_back_rewinds_and_speeding_up_catches_live_again) {
  Toy t;
  t.press(kLeft);
  t.press(kLeft);
  t.frame();
  CHECK(t.in(gr::LiveMode::behind) && std::fabs(t.now - 2 - t.playhead - 10) < 1.1);
  t.press(kUp);
  t.press(kUp);  // 4x: ten seconds caught up in about three and a half
  t.run(2);
  CHECK(t.in(gr::LiveMode::behind));
  t.run(3);
  CHECK(t.in(gr::LiveMode::live) && t.face.settings.speed == 1);
  t.press(kUp);  // live has no faster
  t.frame();
  CHECK(t.in(gr::LiveMode::live) && t.face.settings.speed == 1);
}

TEST(slowing_live_down_falls_behind_and_nothing_plays_past_what_has_come) {
  Toy t;
  t.press(kDown);
  t.run(4);
  CHECK(t.in(gr::LiveMode::behind) && std::fabs(t.playhead - 100) < 0.2);
  Toy end;
  end.press(kLeft);
  end.frame();
  end.ended = true;
  end.run(30);
  CHECK(end.playhead == end.edge());
}

TEST(a_moment_replays_in_the_next_quiet_and_live_comes_back) {
  Toy t;
  t.action = 97;
  offer(t, kill(97));
  t.run(0.5);
  CHECK(t.in(gr::LiveMode::live));  // 98.5 on screen: not quiet yet
  t.run(1.2);
  CHECK(t.in(gr::LiveMode::replay) && t.plan.follow == 3);
  CHECK(t.playhead < 95);
  int slow = 0;
  double low = 1e9, high = 0;
  while (t.in(gr::LiveMode::replay) && t.now < 200) {
    t.frame();
    if (!t.in(gr::LiveMode::replay)) break;
    if (t.plan.play_s < kFrame * 0.5) slow++;
    low = std::min(low, t.playhead);
    high = std::max(high, t.playhead);
  }
  CHECK(slow > 150 && low < 94 && high > 97.9 && high <= 98.01);
  CHECK(t.in(gr::LiveMode::live) && t.plan.follow == -1 && t.now - t.playhead <= 3);
  t.run(40);  // once only
  CHECK(t.in(gr::LiveMode::live));
}

TEST(the_best_goes_first_and_the_rest_wait_their_turn) {
  Toy t;
  offer(t, kill(80, 1, 1));
  offer(t, kill(90, 5, 2));
  t.frame();
  CHECK(t.in(gr::LiveMode::replay) && t.view.on.subject == 2);
  while (t.in(gr::LiveMode::replay)) t.frame();
  t.run(10);
  CHECK(t.in(gr::LiveMode::live));
  t.run(6);
  CHECK(t.in(gr::LiveMode::replay) && t.view.on.subject == 1);
}

TEST(no_replay_by_itself_when_off_held_busy_or_old) {
  Toy off;
  off.view.settings.replays = false;
  Toy held;
  held.hold = true;
  Toy busy;
  for (Toy* t : {&off, &held, &busy}) {
    offer(*t, kill(95));
    for (int i = 0; i < 600; i++) {
      if (t == &busy) t->action = t->playhead;
      t->frame();
      CHECK(t->in(gr::LiveMode::live));
    }
  }
  held.now += 100;  // by now it is old
  held.playhead += 100;
  held.hold = false;
  held.run(1);
  CHECK(held.in(gr::LiveMode::live));
  off.press(kR);  // asked for by hand it still comes
  off.frame();
  CHECK(off.in(gr::LiveMode::replay));
}

TEST(the_watcher_takes_a_replay_over_and_one_asked_for_behind_returns_there) {
  Toy t;
  offer(t, kill(95));
  t.frame();
  CHECK(t.in(gr::LiveMode::replay));
  t.press(kSpace);
  t.run(3);
  CHECK(t.in(gr::LiveMode::behind) && t.playhead < 96 && t.plan.follow == -1);
  t.press(kSpace);
  t.frame();
  const double at = t.playhead;
  t.press(kR);
  t.frame();
  CHECK(t.in(gr::LiveMode::replay));
  while (t.in(gr::LiveMode::replay)) t.frame();
  CHECK(t.in(gr::LiveMode::behind) && std::fabs(t.playhead - at) < 0.05);
}

TEST(the_words_ask_and_set) {
  Toy t;
  ge::console::Console con;
  gr::add_live_words(con, t.view, t.face);
  con.execute("demo_replays 0; demo_replay_speed 0.5; demo_live");
  CHECK(!t.view.settings.replays && t.view.settings.replay.slow_rate == 0.5);
  CHECK(t.face.asks.live);
}
