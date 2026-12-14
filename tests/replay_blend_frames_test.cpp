// Frames a recording is drawn between (engine/replay/blend_frames.hpp): same-body rules, when the
// held frames meet, the fraction, the steady clock, players' own clocks and things' strides.
//
// ge:summary Tests: same-body rules, the ring, the fraction, steady clock, own clocks, strides
// ge:keywords test replay blend ring fraction steady-clock own-clock stride
// ge:skill replay testing
// ge:test tests/replay_blend_frames_test.cpp
#include <cmath>

#include "check.hpp"
#include "replay/blend_frames.hpp"

namespace gr = ge::replay;

namespace {

gr::BlendPlayer body(float x) {
  gr::BlendPlayer p;
  p.present = true;
  p.place = {x, 0, 0};
  return p;
}

gr::BlendThing crate(float x, int model = 3) {
  gr::BlendThing t;
  t.present = true;
  t.model = model;
  t.place = {x, 0, 0};
  return t;
}

gr::BlendFrame frame_at(double time, float x = 0, int level = 1) {
  gr::BlendFrame f;
  f.time = time;
  f.level = level;
  f.things = {crate(0), crate(x)};
  f.players = {body(x)};
  return f;
}

}  // namespace

TEST(a_player_who_moved_too_far_is_not_drawn_between) {
  CHECK(gr::carries_player(body(0), body(150)));
  CHECK(!gr::carries_player(body(0), body(151)));
}

TEST(a_respawn_is_not_drawn_between) {
  gr::BlendPlayer dead = body(0);
  dead.corpse = true;
  CHECK(!gr::carries_player(dead, body(10)));
}

TEST(a_fresh_gib_is_not_drawn_between_but_a_corpse_turning_to_gibs_is) {
  gr::BlendPlayer gibs = body(5);
  gibs.gibbed = true;
  CHECK(!gr::carries_player(body(0), gibs));
  gr::BlendPlayer dead = body(0);
  dead.corpse = true;
  CHECK(gr::carries_player(dead, gibs));
}

TEST(a_thing_needs_its_model_and_200_units) {
  CHECK(gr::carries_thing(crate(0), crate(200)));
  CHECK(!gr::carries_thing(crate(0), crate(201)));
  CHECK(!gr::carries_thing(crate(0), crate(1, 4)));
}

TEST(the_first_frame_meets_nothing) {
  gr::FrameRing ring;
  ring.push(frame_at(1), false);
  CHECK(!ring.pair_meets());
  CHECK(ring.fraction_at(1) == 1);
}

TEST(two_frames_meet_unless_a_seek_or_a_new_level_comes_between) {
  gr::FrameRing ring;
  ring.push(frame_at(1.0), false);
  ring.push(frame_at(1.1), false);
  CHECK(ring.pair_meets());
  ring.push(frame_at(1.2), true);
  CHECK(!ring.pair_meets());
  CHECK(ring.prior_meets());
  ring.push(frame_at(1.3, 0, 2), false);
  CHECK(!ring.pair_meets());
}

TEST(a_frame_not_later_does_not_meet) {
  gr::FrameRing ring;
  ring.push(frame_at(1.0), false);
  ring.push(frame_at(1.0), false);
  CHECK(!ring.pair_meets());
}

TEST(the_fraction_runs_across_the_span) {
  gr::FrameRing ring;
  ring.push(frame_at(1.0), false);
  ring.push(frame_at(1.1), false);
  CHECK(std::abs(ring.fraction_at(1.025) - 0.25f) < 1e-5f);
  CHECK(ring.fraction_at(0.5) == 0);
  CHECK(ring.fraction_at(2) == 1);
}

TEST(a_span_over_a_quarter_second_is_drawn_at_the_newer_frame) {
  gr::FrameRing ring;
  ring.push(frame_at(1.0), false);
  ring.push(frame_at(1.3), false);
  CHECK(ring.fraction_at(1.1) == 1);
}

TEST(a_frame_ahead_counts_within_a_quarter_second_on_the_level) {
  gr::FrameRing ring;
  ring.push(frame_at(1.0), false);
  ring.push(frame_at(1.1), false);
  ring.peek(frame_at(1.2), true);
  CHECK(ring.ahead_meets());
  ring.peek(frame_at(1.2), false);
  CHECK(!ring.ahead_meets());
  ring.peek(frame_at(1.4), true);
  CHECK(!ring.ahead_meets());
  ring.push(frame_at(1.2), false);
  CHECK(ring.ahead() == nullptr);
}

TEST(the_steady_clock_starts_on_the_stamp_and_learns_the_pace) {
  gr::EvenTime clock;
  CHECK(clock.feed(1.0) == 1.0);
  CHECK(std::abs(clock.feed(1.02) - 1.02) < 1e-12);
  // pace 0.02: due 1.04, stamp 1.05 is 0.01 late, so 1.04 + 0.001
  CHECK(std::abs(clock.feed(1.05) - 1.041) < 1e-12);
}

TEST(the_steady_clock_takes_a_jump_or_a_seek_back_as_it_is) {
  gr::EvenTime clock;
  clock.feed(1.0);
  clock.feed(1.02);
  CHECK(clock.feed(2.0) == 2.0);
  CHECK(clock.feed(1.5) == 1.5);
}

TEST(player_offsets_stay_zero_without_speeds) {
  gr::BlendFrame a = frame_at(1.0, 0), b = frame_at(1.05, 10);
  gr::settle_player_offsets(a, b);
  CHECK(b.players[0].own_clock == 0);
}

TEST(a_player_who_moved_further_than_the_span_runs_ahead_held_to_16_ms) {
  gr::BlendFrame a = frame_at(1.0, 0), b = frame_at(1.05, 30);
  for (gr::BlendFrame* f : {&a, &b}) {
    f->players[0].velocity = {300, 0, 0};
    f->players[0].velocity_read = true;
  }
  gr::settle_player_offsets(a, b);
  // moved 30 / 300 = 0.1 s against a 0.05 s span: lead 0.05, times 0.85, held to 0.016
  CHECK(b.players[0].own_clock == 0.016);
}

TEST(a_thing_that_steps_after_standing_still_gets_a_stride) {
  gr::FrameRing ring;
  gr::ThingStrides strides;
  for (int k = 0; k < 7; ++k) {
    ring.push(frame_at(1.0 + k * 0.014, 0), false);
    strides.advance(ring, true, 1);
  }
  ring.push(frame_at(1.1, 8), false);
  strides.advance(ring, true, 1);
  const gr::BlendThing& target = ring.newer()->things[1];
  const auto halfway = strides.pose(1, target, ring.older()->time + 0.05);
  CHECK(halfway.has_value() && std::abs(halfway->first[0] - 4) < 1e-4f);
  CHECK(!strides.pose(1, target, ring.older()->time + 0.2).has_value());
}

TEST(player_slots_and_strides_switched_off_never_stride) {
  gr::FrameRing ring;
  gr::ThingStrides strides;
  ring.push(frame_at(1.0, 0), false);
  strides.advance(ring, false, 1);
  ring.push(frame_at(1.1, 8), false);
  strides.advance(ring, false, 1);
  CHECK(!strides.pose(1, ring.newer()->things[1], 1.05).has_value());
  gr::ThingStrides slots;
  slots.advance(ring, true, 2);
  CHECK(!slots.pose(1, ring.newer()->things[1], 1.05).has_value());
}
