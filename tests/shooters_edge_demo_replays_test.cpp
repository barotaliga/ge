// ACTION REPLAYS OVER WHAT IS WATCHED (games/shooters_edge/client/demos/demo_replays.hpp) on a
// short match written in code: slot 1 throws slot 2 up with a rocket and kills him in the air with
// the next, and later kills four in nine seconds. Played as a recording and as a live broadcast of
// the same bytes: both moments are found, the air gib's replay opens before the shot that threw
// him, the camera is on slot 1 while it is on, and the picture and the camera come back to where
// they were.
//
// ge:summary Action replays on a recording and a live broadcast: found, shown, skipped, left
// ge:keywords action-replay demo_replays live_scan air-gib launch streak live rewind back-to-live
// ge:keywords autotrack test
// ge:skill shooter replay
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/demos/demo_follow.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge_replay_watch.hpp"
#include "tv/growing_file.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::replay;
namespace sh = ge::shooter;

using replay_watch::kFrame;
using replay_watch::of_kind;

namespace {

constexpr double kFired = 9.5, kThrown = 10, kGibbed = 11, kStreak = 29;

// `outlived`: slot 1 dies between his second rocket and its hit.
std::vector<uint8_t> write_match(bool outlived) {
  cl::MatchScript s;
  s.frame_s = static_cast<float>(kFrame);
  s.frames = 800;
  const auto frame = [](double t) { return static_cast<size_t>(std::lround(t / kFrame)); };
  const size_t n = static_cast<size_t>(s.frames);
  const std::array<sh::Vec3f, 4> home{
      sh::Vec3f{40, 40, 24}, {100, 200, 24}, {430, 240, 24}, {400, 40, 24}};
  for (size_t k = 0; k < 4; k++) {
    cl::MatchPlayer p;
    p.name = "p" + std::to_string(k);
    p.origins.assign(n, home[k]);
    p.health.assign(n, 100);
    p.armour.assign(n, 0);
    p.weapon.assign(n, 32);
    p.frags.assign(n, 0);
    s.players.push_back(p);
  }
  const auto kill = [&](int victim, double t) {
    for (size_t i = frame(t); i < std::min(n, frame(t + 1.5)); i++)
      s.players[static_cast<size_t>(victim)].health[i] = -60;
    for (size_t i = frame(t); i < n; i++) s.players[1].frags[i]++;
  };
  const auto rocket = [&](double from, double to, sh::Vec3f end) {
    s.rockets.push_back(
        {static_cast<int>(frame(from)), static_cast<int>(frame(to)), {100, 200, 40}, end});
  };
  rocket(kFired, kThrown, {430, 240, 20});
  for (size_t i = frame(kThrown); i <= frame(kGibbed); i++) {
    const float u = static_cast<float>(static_cast<double>(i) * kFrame - kThrown);
    s.players[2].origins[i].z = 24 + 620 * u - 400 * u * u;
  }
  rocket(kGibbed - 0.4, kGibbed, {430, 240, 230});
  kill(2, kGibbed);
  kill(2, kStreak - 9);
  kill(3, kStreak - 6);
  kill(2, kStreak - 3);
  kill(3, kStreak);
  if (outlived)
    for (size_t i = frame(kGibbed - 0.5); i < frame(kGibbed + 1.5); i++)
      s.players[1].health[i] = -60;
  return cl::write_multiview_match(s);
}

const std::vector<uint8_t>& match_bytes() {
  static const std::vector<uint8_t> bytes = write_match(false);
  return bytes;
}

struct Watched : replay_watch::Watched {  // the match, on its first player
  Watched() : replay_watch::Watched(match_bytes(), 0) {}
};

// The same match as a TV node's stream, a second of it a block.
struct Broadcast {
  cl::DemoPlayback p;
  cl::Timedemo t;
  cl::TvLive live;
  ge::tv::Watch watch;
  ge::tv::GrowingFile tv;
  const std::vector<uint8_t>* match = &match_bytes();
  size_t sent = 0;
  double now = 0;
  std::string line, error;
  std::vector<std::string> said;
  std::array<bool, 64> keys{};

  Broadcast() {
    tv.start("quakeworld");
    tv.clock(0);
    watch.have_header = true;
    p.replays.watched = true;
    t.paced = true;
  }
  // The first `s` seconds broadcast with nobody here: a viewer who joins now is sent them at once.
  void missed(double s) {
    while (now < s) broadcast();
  }
  void broadcast() {
    now += kFrame;
    const std::vector<uint8_t>& all = *match;
    const size_t due = std::min(
        all.size(), static_cast<size_t>(static_cast<double>(all.size()) * std::min(now / 40, 1.0)));
    tv.append(std::span<const uint8_t>(all).subspan(sent, due - sent));
    sent = due;
    tv.clock(static_cast<int64_t>(now * 1000));
  }
  void step() {
    broadcast();
    watch.stream = tv.output();
    CHECK(cl::tv_live_take(live, watch, cl::watched_demo(p, t), line, error) !=
          cl::TvLiveTake::failed);
    cl::watch_live_step(p, t, live, watch, {keys, -1, -1, false}, 1280, 720, kFrame, now, said,
                        error);
    keys.fill(false);
  }
  double edge() const { return p.replays.scan ? p.replays.scan->edge_s() : 0; }
  gr::LiveMode mode() const { return p.replays.view.mode; }
};

constexpr int kKeyB = 5, kKeyR = 21, kKeyS = 22, kKeyJ = 13;

}  // namespace

TEST(both_moments_are_found_with_the_shot_that_threw_him) {
  cl::Timedemo t = replay_watch::opened(match_bytes());
  cl::DemoScan scan;
  std::string error;
  CHECK(cl::scan_demo(t.start, scan, error));
  CHECK(scan.kills.size() == 5 && scan.kills[0].launched && scan.kills[0].launcher == 1);
  const gr::Highlights h = cl::demo_highlights(scan, -1);
  int gibs = 0, streaks = 0;
  for (const gr::Highlight& x : h.list) {
    if (of_kind(x, "air-kill")) {
      gibs++;
      CHECK_MSG(std::fabs(x.from_s - (kFired - sh::kStoryLeadS)) < 0.15,
                "opens at " + std::to_string(x.from_s));
    }
    streaks += of_kind(x, "streak") ? 1 : 0;
  }
  CHECK(gibs == 1 && streaks == 1);
}

TEST(a_recording_shows_the_air_gib_again_and_goes_on_where_it_stopped) {
  Watched w;
  CHECK(w.to_replay());
  CHECK(of_kind(w.moment(), "air-kill") && w.moment().subject == 1);
  const double left = w.p.replays.view.back_to_s;
  CHECK(left > kGibbed && w.t.timeline.t < kFired);  // it opens before the shot
  double slowest = 1;
  while (w.on()) {
    CHECK(w.t.demo.track == 1 && w.t.demo.state.player == 1);
    w.step();
    if (w.p.replays.played > 0) slowest = std::min(slowest, w.p.replays.played / kFrame);
  }
  CHECK(slowest < 0.5);  // in slow motion
  CHECK_MSG(std::fabs(w.t.timeline.t - left) < 0.11,
            "left at " + std::to_string(left) + ", back at " + std::to_string(w.t.timeline.t));
  CHECK(w.t.demo.track == 0);
  // Not a second time; the streak later has its own.
  CHECK(w.to_replay());
  CHECK(of_kind(w.moment(), "streak"));
}

// A run of kills watched as it happened, through the killer's eyes, is not shown again; asked for
// by hand it is, and an air gib is worth a second look either way.
TEST(a_streak_just_watched_is_no_replay) {
  replay_watch::Watched w(match_bytes(), 1);
  CHECK(w.to_replay());
  CHECK(of_kind(w.moment(), "air-kill"));
  while (w.on()) w.step();
  CHECK(!w.to_replay());
  CHECK(w.t.timeline.t > kStreak + 2);
  w.p.seek_ask = kStreak + 1;
  w.step();
  w.keys[kKeyR] = true;
  w.step();
  CHECK(w.on() && of_kind(w.moment(), "streak"));

  // Live too.
  Broadcast b;
  b.t.demo.track = b.p.track = 1;
  bool streak = false;
  while (b.now < 39.5) {
    b.step();
    streak = streak || (b.mode() == gr::LiveMode::replay && of_kind(b.p.replays.view.on, "streak"));
  }
  CHECK(!streak);
}

// What is drawn off the frames before is told of every jump, a replay's too.
TEST(every_jump_in_time_is_counted) {
  Watched w;
  for (int i = 0; i < 10; i++) w.step();
  CHECK(w.p.jumps == 0u);
  w.p.seek_ask = 8;
  w.step();
  CHECK(w.p.jumps == 1u);
  CHECK(w.to_replay());
  const uint32_t into = w.p.jumps;
  CHECK(into >= 2u);
  while (w.on()) w.step();
  CHECK(w.p.jumps > into);
}

TEST(the_pointer_goes_with_the_bar_and_comes_back_with_a_move) {
  cl::DemoPlayback p;
  p.shown_until = 10;
  CHECK(cl::playback_bar_shown(p, 9) && cl::playback_pointer_shown(p, 9));
  CHECK(!cl::playback_bar_shown(p, 11) && !cl::playback_pointer_shown(p, 11));
  cl::playback_controls(p, {{}, 50, 50, false}, 1280, 720, 60, 11, false);
  CHECK(cl::playback_bar_shown(p, 12) && cl::playback_pointer_shown(p, 12));
  CHECK(!cl::playback_pointer_shown(p, 11 + cl::kBarShowS + 0.1));
  p.paused = true;  // the bar stays, and the pointer with it
  CHECK(cl::playback_bar_shown(p, 60) && cl::playback_pointer_shown(p, 60));
  p.paused = false;
  p.bar = 2;  // a bar that always shows leaves the pointer to rest all the same
  CHECK(cl::playback_bar_shown(p, 60) && !cl::playback_pointer_shown(p, 60));
  p.bar = 0;  // no bar: a pause has nothing to show the way back with, so it rests too
  p.paused = true;
  CHECK(!cl::playback_bar_shown(p, 60) && !cl::playback_pointer_shown(p, 60));
}

TEST(a_spectators_pointer_rests_until_it_moves) {
  cl::DemoPlayback p;
  p.paused = true;  // left over from a demo: a server's match has no pause of his
  CHECK(cl::playback_pointer_seen(p, 50, 50, 10));
  CHECK(cl::playback_pointer_seen(p, 50, 50, 10 + cl::kBarShowS - 0.1));
  CHECK(!cl::playback_pointer_seen(p, 50, 50, 10 + cl::kBarShowS + 0.1));
  CHECK(cl::playback_pointer_seen(p, 51, 50, 60));
}

// A dead man's view is the floor: the one he killed shows it.
TEST(a_kill_by_one_already_dead_is_seen_by_its_victim) {
  replay_watch::Watched w(write_match(true), 0);
  CHECK(w.to_replay());
  CHECK(of_kind(w.moment(), "air-kill") && w.moment().subject == 1);
  while (w.on()) {
    CHECK(w.t.demo.track == 2 && w.t.demo.state.player == 2);
    w.step();
  }
  CHECK(w.t.demo.track == 0);
  CHECK(w.to_replay());  // the streak he lived through is his own
  CHECK(of_kind(w.moment(), "streak"));
  CHECK(w.t.demo.track == 1);
}

TEST(a_replay_is_skipped_asked_for_and_turned_off) {
  Watched w;
  CHECK(w.to_replay());
  const double left = w.p.replays.view.back_to_s;
  w.keys[kKeyS] = true;
  w.step();
  CHECK(!w.on() && std::fabs(w.t.timeline.t - left) < 0.11);
  w.keys[kKeyR] = true;  // the last moment again
  w.step();
  CHECK(w.on() && of_kind(w.moment(), "air-kill"));
  // A player picked during it is who is watched after it.
  w.t.demo.track = 3;
  w.step();
  CHECK(w.t.demo.track == 1);
  w.keys[kKeyS] = true;
  w.step();
  CHECK(w.t.demo.track == 3);

  // The console's words do what the keys do.
  ge::console::Console con{false};
  Watched typed;
  cl::add_playback_commands(con, typed.p, typed.t);
  con.execute("demo_replays 1");
  CHECK(typed.to_replay());
  con.execute("demo_replay_skip");
  typed.step();
  CHECK(!typed.on());
  con.execute("demo_replay");
  typed.step();
  CHECK(typed.on() && of_kind(typed.moment(), "air-kill"));

  Watched off;
  off.p.replays.view.settings.replays = false;
  CHECK(!off.to_replay());
  Watched film;  // nobody watches: a film, a benchmark
  film.p.replays.watched = false;
  CHECK(!film.to_replay());
  Watched menu;
  menu.p.replays.hold = true;
  CHECK(!menu.to_replay());
}

TEST(a_seek_during_a_replay_is_the_watchers) {
  Watched w;
  CHECK(w.to_replay());
  w.p.seek_ask = 30;
  w.step();
  CHECK(!w.on() && std::fabs(w.t.timeline.t - 30) < 0.11 && w.t.demo.track == 0);
}

TEST(a_live_match_shows_the_air_gib_again_and_is_live_after_it) {
  Broadcast b;
  b.t.demo.track = -1;
  while (b.now < 38 && b.mode() != gr::LiveMode::replay) b.step();
  CHECK(b.mode() == gr::LiveMode::replay);
  CHECK(of_kind(b.p.replays.view.on, "air-kill") && b.t.timeline.t < kFired);
  b.step();
  CHECK(b.t.demo.state.player == 1);
  while (b.now < 39 && b.mode() == gr::LiveMode::replay) b.step();
  CHECK(b.mode() == gr::LiveMode::home);
  CHECK_MSG(b.edge() - b.t.timeline.t < 3.5,
            "behind by " + std::to_string(b.edge() - b.t.timeline.t));
}

TEST(a_live_match_is_rewound_paused_and_brought_back) {
  Broadcast b;
  b.p.replays.view.settings.replays = false;
  while (b.now < 20) b.step();
  CHECK(b.mode() == gr::LiveMode::home && b.edge() - b.t.timeline.t < 3.5);
  CHECK_MSG(b.edge() > 15,
            "come to " + std::to_string(b.edge()) + ", played to " +
                std::to_string(b.t.timeline.t) + ", kills " +
                std::to_string(b.p.replays.scan ? b.p.replays.scan->scan().kills.size() : 99) +
                " open " + std::to_string(b.live.open) + " " + b.error + " bytes " +
                std::to_string(b.t.demo.bytes.size()));
  b.p.seek_ask = 5;  // before anything a snapshot holds: from the broadcast's start
  b.step();
  CHECK(b.mode() == gr::LiveMode::behind && std::fabs(b.t.timeline.t - 5) < 0.2);
  b.keys[kKeyJ] = true;
  b.step();
  CHECK(b.t.timeline.t < 1);
  b.p.paused = true;
  const double here = b.t.timeline.t;
  for (int i = 0; i < 20; i++) b.step();
  CHECK(b.t.timeline.t == here && b.edge() > 20);
  b.keys[kKeyB] = true;
  b.step();
  CHECK(b.mode() == gr::LiveMode::home && !b.p.paused && b.edge() - b.t.timeline.t < 3.5);
  const double back = b.t.timeline.t;
  for (int i = 0; i < 40; i++) b.step();
  CHECK(b.t.timeline.t > back + 1);
}

TEST(autotrack_watches_a_live_match) {
  ge::console::Console con{false};
  Broadcast b;
  cl::add_playback_commands(con, b.p, b.t);
  b.p.replays.view.settings.replays = false;
  con.run_now("autotrack");
  bool on_hot = false;
  while (b.now < 36) {
    b.step();
    if (b.t.timeline.t > kStreak - 2 && b.t.timeline.t < kStreak)
      on_hot = on_hot || b.t.demo.state.player == 1;
  }
  CHECK(on_hot);
}

// A viewer who joins in the middle is sent the level from its start: the picture is what is on now
// from its first frames, in a player's eyes, and not the empty level the server began with.
TEST(a_live_match_joined_midway_shows_what_is_on_now_through_a_player) {
  Broadcast b;
  b.missed(20);
  for (int i = 0; i < 4; i++) b.step();
  CHECK(b.t.timeline.t > 20 - cl::kLostLiveS);
  for (int i = 0; i < 40; i++) b.step();
  CHECK(b.mode() == gr::LiveMode::home);
  CHECK(b.edge() - b.t.timeline.t < cl::kLostLiveS);
  // Slot 1 has every kill: the hottest player, with nobody asked for.
  CHECK(b.p.autotrack == 0);
  CHECK(b.t.demo.state.player == 1);
  CHECK(!b.t.demo.state.eye_unset && !b.t.demo.state.intermission);
  CHECK(b.t.demo.state.stats[cl::kStatHealth] == 100);
  // A page left in the background and brought back is at live again too.
  for (int i = 0; i < 200; i++) b.broadcast();
  b.step();
  CHECK(b.edge() - b.t.timeline.t < cl::kLostLiveS);
  // A player picked is who is watched, until he leaves.
  b.t.demo.track = b.p.track = 3;
  for (int i = 0; i < 40; i++) b.step();
  CHECK(b.t.demo.state.player == 3);
}

// A page's button and its scores: on by itself in a live match, off when a player is picked by his
// name, on again at a press, off with the picture where it is.
TEST(a_player_picked_by_name_turns_auto_tracking_off_and_the_button_on_again) {
  Broadcast b;
  b.missed(20);
  const auto some = [&b] {
    for (int i = 0; i < 20; i++) b.step();
  };
  some();
  CHECK(cl::auto_track_of(b.p, b.t, true) == cl::AutoTrack::on);
  CHECK(b.t.demo.state.player == 1);
  CHECK(cl::follow_name(b.p, b.t, "p3"));
  CHECK(cl::auto_track_of(b.p, b.t, true) == cl::AutoTrack::off);
  some();
  CHECK(b.t.demo.state.player == 3);
  CHECK(!cl::follow_name(b.p, b.t, "nobody") && !cl::follow_slot(b.p, b.t, 9));
  cl::auto_track(b.p, b.t, true);
  some();
  CHECK(cl::auto_track_of(b.p, b.t, true) == cl::AutoTrack::on);
  CHECK(b.t.demo.state.player == 1);
  cl::auto_track(b.p, b.t, false);
  CHECK(b.p.track == 1);
  CHECK(cl::auto_track_of(b.p, b.t, true) == cl::AutoTrack::off);
  // One player's own view has nobody else to go to.
  CHECK(cl::auto_track_of(b.p, b.t, false) == cl::AutoTrack::none);
}

// The same over a recording, with the console's settings bound to it.
TEST(a_recording_is_followed_by_name_and_by_the_button) {
  ge::console::Console con{false};
  Watched w;
  cl::add_playback_commands(con, w.p, w.t);
  for (int i = 0; i < 4; i++) w.step();
  CHECK(cl::many_eyes(w.t.demo));
  CHECK(cl::auto_track_of(w.p, w.t, true) == cl::AutoTrack::off);
  CHECK(cl::follow_name(w.p, w.t, "P2"));  // his letters, when nobody is named just so
  CHECK(w.t.demo.track == 2);
  cl::auto_track(w.p, w.t, true);
  CHECK(w.p.autotrack == 1 && cl::auto_track_of(w.p, w.t, true) == cl::AutoTrack::on);
  CHECK(cl::follow_slot(w.p, w.t, 0));
  CHECK(w.p.autotrack == 0 && w.p.track == 0);
}

TEST(another_players_recording_of_the_same_level_keeps_the_world) {
  using enum cl::TimedemoStep;
  cl::LevelSeen seen;
  cl::DemoState s;
  s.map = "q2dm1";
  s.models = {"", "maps/q2dm1.bsp", "models/a.md2"};
  s.player = 0;
  CHECK(cl::keep_level(seen, s, new_level) == new_level);  // nothing made yet
  CHECK(cl::keep_level(seen, s, new_level) == new_level);  // the same man: the level began again
  s.player = 2;
  CHECK(cl::keep_level(seen, s, new_level) == frame);  // his own recording of it
  CHECK(cl::keep_level(seen, s, frame) == frame);
  s.player = 1;
  s.models[2] = "models/b.md2";
  CHECK(cl::keep_level(seen, s, new_level) == new_level);  // made for other models
  s.player = 0;
  s.map = "q2dm2";
  CHECK(cl::keep_level(seen, s, new_level) == new_level);
  CHECK(cl::keep_level(seen, s, error) == error);
}

TEST(a_live_match_with_one_player_rides_him) {
  cl::MatchScript s;
  s.frame_s = static_cast<float>(kFrame);
  s.frames = 800;
  const size_t n = static_cast<size_t>(s.frames);
  cl::MatchPlayer p;
  p.name = "alone";
  p.origins.assign(n, {100, 200, 24});
  p.health.assign(n, 77);
  p.armour.assign(n, 0);
  p.weapon.assign(n, 32);
  p.frags.assign(n, 0);
  s.players.push_back(p);
  const std::vector<uint8_t> bytes = cl::write_multiview_match(s);
  Broadcast b;
  b.match = &bytes;
  b.missed(15);
  for (int i = 0; i < 20; i++) b.step();
  const cl::DemoState& now = b.t.demo.state;
  CHECK(now.player == 0);
  CHECK(!now.eye_unset && now.eye.x == 100 && now.eye.y == 200);
  CHECK(b.edge() - b.t.timeline.t < cl::kLostLiveS);
}
