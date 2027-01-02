// The replay sync (engine/replay/sync.hpp) over a made match whose truth is known: four players
// run seeded paths for ten minutes, frag each other and pick items up; each view is one player's
// recording, started late on its own clock. Views that carry the server's clock are placed
// exactly; views without are placed by the events they share, to within the events' own grain;
// players seen in two views refine that to a few milliseconds and find a clock that runs fast;
// a clock that runs unevenly is followed; a player standing still refines nothing; a view that
// shares too little, or saw another match, is left unplaced with the reason; an eye may switch only
// where both views are confirmed.
//
// ge:summary Tests: replay sync by clock, events and paths against a made match's true offsets
// ge:keywords test replay-merge sync offset drift confidence span can_switch events paths clock
// ge:skill replay testing
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "replay/sync.hpp"
#include "replay/sync_trial.hpp"

using namespace ge::replay::trial;
namespace gr = ge::replay;

TEST(views_with_the_servers_clock_are_placed_exactly) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  a.start_ms = 4000;
  a.clock = true;
  Recording b;
  b.player = 1;
  b.start_ms = 61500;
  b.clock = true;
  const std::vector<gr::ViewTimeline> views = {view(t, a), view(t, b)};
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  CHECK(s.size() == 2);
  if (s.size() != 2) return;
  CHECK(s[0].placed && s[1].placed);
  CHECK(s[0].method == gr::SyncMethod::clock);
  CHECK(s[0].offset_ms == 4000);
  CHECK(s[1].offset_ms == 61500);
  CHECK(s[1].error_ms == 0);
  CHECK(s[1].drift_ppm == 0);
  // The timeline is the server's clock; the second view covers it from when it began.
  CHECK(gr::to_timeline(s[1], 1000) == 62500);
  CHECK(gr::confidence_at(s[0], 30000) == 1);
  CHECK(gr::confidence_at(s[1], 30000) == 0);
  CHECK(!gr::can_switch(s[0], s[1], 30000, 0.5F));
  CHECK(gr::can_switch(s[0], s[1], 300000, 0.5F));
  CHECK(!gr::can_switch(s[0], s[1], kMatchMs + 60000, 0.5F));
}

TEST(views_without_a_clock_are_placed_by_the_events_they_share) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  a.start_ms = 0;
  a.paths = false;
  Recording b;
  b.player = 1;
  b.start_ms = 12345;
  b.jitter_ms = 40;
  b.paths = false;
  const std::vector<gr::ViewTimeline> views = {view(t, a), view(t, b)};
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 2) return;
  // No clock anywhere: the first view's own time is the timeline.
  CHECK(s[0].placed && s[0].offset_ms == 0);
  CHECK(s[1].placed);
  CHECK(s[1].method == gr::SyncMethod::events);
  CHECK_MSG(off(s[1].offset_ms, 12345) <= 40, std::to_string(s[1].offset_ms));
  CHECK(s[1].evidence >= 30);
  CHECK(s[1].error_ms <= 40);
  // Confirmed round the events, never as surely as a clock.
  const float c = gr::confidence_at(s[1], gr::to_timeline(s[1], views[1].events[5].local_ms));
  CHECK(c >= 0.6F && c < 1);
}

TEST(players_seen_in_two_views_refine_the_offset) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  a.start_ms = 0;
  Recording b;
  b.player = 1;
  b.start_ms = 12345;
  b.jitter_ms = 90;
  const std::vector<gr::ViewTimeline> views = {view(t, a), view(t, b)};
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 2) return;
  CHECK(s[1].method == gr::SyncMethod::paths);
  CHECK_MSG(off(s[1].offset_ms, 12345) <= 2, std::to_string(s[1].offset_ms));
  CHECK(s[1].evidence >= 10);
  CHECK(s[1].drift_ppm == 0);
  // A stretch where the other player was in sight is surer than the events alone.
  float best = 0;
  for (const gr::SyncSpan& p : s[1].spans) best = p.confidence > best ? p.confidence : best;
  CHECK(best > 0.95F);
  for (size_t i = 1; i < s[1].spans.size(); i++)
    CHECK(s[1].spans[i - 1].to_ms <= s[1].spans[i].from_ms);
}

TEST(a_clock_that_runs_fast_is_found_as_drift) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  a.start_ms = 0;
  Recording b;
  b.player = 1;
  b.start_ms = 5000;
  b.fast_ppm = 200;
  b.jitter_ms = 20;
  const std::vector<gr::ViewTimeline> views = {view(t, a), view(t, b)};
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 2) return;
  CHECK(s[1].method == gr::SyncMethod::paths);
  // The view's clock is fast, so the timeline falls behind it: about -200 parts in a million.
  CHECK_MSG(s[1].drift_ppm < -180 && s[1].drift_ppm > -220, std::to_string(s[1].drift_ppm));
  // Any moment of the view lands within a few milliseconds of the truth.
  for (const int64_t server : {int64_t{20000}, int64_t{300000}, int64_t{590000}})
    CHECK_MSG(off(gr::to_timeline(s[1], local(b, server)), server) <= 5,
              std::to_string(gr::to_timeline(s[1], local(b, server)) - server));
}

TEST(a_player_standing_still_refines_nothing) {
  const Truth t = match(true);
  // The second view sees only the first view's player, who never moves.
  Recording a;
  a.player = 0;
  a.start_ms = 0;
  Recording b;
  b.player = 1;
  b.start_ms = 12345;
  b.jitter_ms = 40;
  std::vector<gr::ViewTimeline> views = {view(t, a), view(t, b)};
  views[0].paths.resize(1);                                                // its own player alone
  views[1].paths.erase(views[1].paths.begin() + 1, views[1].paths.end());  // player 0 as seen
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 2) return;
  CHECK(s[1].placed);
  CHECK(s[1].method == gr::SyncMethod::events);
}

TEST(a_view_that_shares_too_little_is_left_unplaced_with_the_reason) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  a.start_ms = 0;
  a.paths = false;
  Recording few;
  few.player = 1;
  few.start_ms = 9000;
  few.paths = false;
  few.events_kept = 2;
  std::vector<gr::ViewTimeline> views = {view(t, a), view(t, few)};
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 2) return;
  CHECK(!s[1].placed);
  CHECK(s[1].note == "it shares 2 events with the placed views; 3 are needed");
  CHECK(gr::confidence_at(s[1], 100000) == 0);
  // Only the item that comes back every thirty seconds: every multiple of thirty fits.
  for (gr::ViewTimeline& v : views) {
    std::vector<gr::SyncEvent> item;
    for (const gr::SyncEvent& e : view(t, a).events)
      if (e.key == 7) item.push_back({e.local_ms - (&v == &views[1] ? 9000 : 0), 7});
    v.events = item;
  }
  CHECK(gr::sync_views(views, {}, s));
  CHECK(!s[1].placed);
  CHECK(s[1].note.find("it shares 0 events") != std::string::npos);
}

TEST(a_recording_whose_own_clock_runs_unevenly_is_followed) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  Recording b;
  b.player = 1;
  b.start_ms = 12345;
  b.jitter_ms = 40;
  b.fast_ppm = -20000;  // two parts in a hundred slow, and four parts faster and back
  b.uneven = 0.04;
  for (const bool paths : {true, false}) {
    b.paths = paths;
    const std::vector<gr::ViewTimeline> views = {view(t, a), view(t, b)};
    std::vector<gr::ViewSync> s;
    CHECK(gr::sync_views(views, {}, s));
    if (s.size() != 2) return;
    CHECK_MSG(s[1].placed, s[1].note);
    CHECK(!s[1].bends.empty());
    CHECK(s[1].method == (paths ? gr::SyncMethod::paths : gr::SyncMethod::events));
    // Wherever the sync says it is sure it is right: to the width of a few pictures where paths
    // were fitted, and by events alone to what a clock can wander between two of them.
    int64_t worst = 0;
    for (int64_t server = 20000; server < kMatchMs - 20000; server += 500) {
      const int64_t at = gr::to_timeline(s[1], local(b, server));
      if (gr::confidence_at(s[1], at) < (paths ? 0.9F : 0.5F)) continue;
      worst = std::max(worst, off(at, server));
    }
    CHECK_MSG(worst <= (paths ? 130 : 600), std::to_string(worst));
    // And back again.
    for (const int64_t l :
         {int64_t{-500}, int64_t{0}, int64_t{70000}, int64_t{300000}, int64_t{900000}})
      CHECK(off(gr::to_local(s[1], gr::to_timeline(s[1], l)), l) <= 1);
  }
}

// Sums are bound to the order they are taken in, and two machines sort equal times differently.
TEST(samples_at_one_moment_say_the_same_in_any_order) {
  for (uint32_t seed = 1; seed <= 20; seed++) {  // one order alone may round to the same bits
    ge::core::Rng rng{seed};
    gr::ViewTimeline v;
    v.player = 0;
    v.end_ms = 2 * kMatchMs;
    int64_t ms = 0;
    for (int i = 0; i < 60; i++) {
      ms += 1 + static_cast<int64_t>(ge::core::next(rng) * 20000);
      for (int k = 0; k < 4; k++) {
        const auto late = static_cast<int64_t>(ge::core::next(rng) * 90);
        v.clock.push_back({ms, ms + ms / 499 + late});
      }
    }
    gr::ViewTimeline turned = v;
    for (size_t i = 0; i + 3 < turned.clock.size(); i += 4)
      std::swap(turned.clock[i], turned.clock[i + 3]);
    std::vector<gr::ViewSync> a, b;
    CHECK(gr::sync_views(std::vector{v}, {}, a));
    CHECK(gr::sync_views(std::vector{turned}, {}, b));
    CHECK_BITS(a[0].drift_ppm, b[0].drift_ppm);
    CHECK(a[0].drift_ppm != 0);
    CHECK(a[0].offset_ms == b[0].offset_ms);
  }
}

TEST(another_match_on_the_map_is_never_joined) {
  Truth one = match(), two = other_match();
  add_calls(one);
  add_calls(two);
  Recording a;
  a.player = 0;
  Recording b;
  b.player = 1;
  b.start_ms = 700;
  Recording c;
  c.player = 2;
  c.start_ms = 5000;
  for (const bool clock : {false, true}) {
    a.clock = b.clock = c.clock = clock;
    // Their countdowns and minute calls line up to the millisecond: 19 events, a third of all.
    std::vector<gr::ViewTimeline> views = {view(one, a), view(two, b), view(one, c)};
    std::vector<gr::ViewSync> s;
    CHECK(gr::sync_views(views, {}, s));
    if (s.size() != 3) return;
    CHECK(s[0].placed && s[2].placed);
    CHECK(!s[1].placed);
    CHECK_MSG(s[1].note.find("another match") != std::string::npos, s[1].note);
    // The odd one given first does not keep the other two apart.
    std::swap(views[0], views[1]);
    CHECK(gr::sync_views(views, {}, s));
    CHECK(!s[0].placed && s[1].placed && s[2].placed);
  }
}

TEST(a_third_view_is_placed_against_those_already_placed) {
  const Truth t = match();
  Recording a;
  a.player = 0;
  a.start_ms = 2000;
  a.clock = true;
  Recording b;
  b.player = 1;
  b.start_ms = 30000;
  b.jitter_ms = 30;
  Recording c;
  c.player = 2;
  c.start_ms = 200000;
  c.jitter_ms = 30;
  const std::vector<gr::ViewTimeline> views = {view(t, c), view(t, b), view(t, a)};
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 3) return;
  CHECK(s[2].method == gr::SyncMethod::clock);
  CHECK_MSG(off(s[1].offset_ms, 30000) <= 2, std::to_string(s[1].offset_ms));
  CHECK_MSG(off(s[0].offset_ms, 200000) <= 2, std::to_string(s[0].offset_ms));
  // The late view covers nothing before it began.
  CHECK(!gr::can_switch(s[2], s[0], 100000, 0.5F));
  CHECK(gr::can_switch(s[2], s[1], 100000, 0.5F) || gr::confidence_at(s[1], 100000) < 0.5F);
}
