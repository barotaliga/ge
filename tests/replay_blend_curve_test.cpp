// The numbers of drawing between frames (engine/replay/blend_curve.hpp): the short turn, the knot
// and the cubic through the frames either side.
//
// ge:summary Tests: short turns, knots, the cubic
// ge:keywords test replay blend turn knot cubic
// ge:skill replay testing
// ge:test tests/replay_blend_curve_test.cpp
#include "check.hpp"
#include "replay/blend_curve.hpp"

namespace gr = ge::replay;

TEST(turns_go_the_short_way) {
  CHECK(gr::turn_between(350, 10) == 20);
  CHECK(gr::turn_between(10, 350) == -20);
  CHECK(gr::turn_between(0, 720 + 30) == 30);
}

TEST(half_a_turn_goes_back_from_the_first_side) {
  CHECK(gr::turn_between(0, 180) == -180);
  CHECK(gr::turn_between(180, 0) == 180);
}

TEST(an_angle_turns_by_its_share) { CHECK(gr::angle_toward(350, 10, 0.5f) == 360); }

TEST(a_knot_is_still_where_the_value_stops_or_turns) {
  CHECK(gr::knot_pace(0, 5, 1) == 0);
  CHECK(gr::knot_pace(4, -2, 1) == 0);
}

TEST(a_knot_is_the_weighted_mean_held_to_three_times_the_smaller) {
  CHECK(gr::knot_pace(2, 4, 1) == 3);
  CHECK(gr::knot_pace(1, 100, 1) == 3);
  CHECK(gr::knot_pace(-2, -4, 1) == -3);
}

TEST(with_no_sides_the_cubic_is_a_straight_line) {
  const gr::SpanSides none;
  CHECK(gr::curve_value(10, 8, none, 0.25f) == 12);
  CHECK(gr::curve_value(10, 8, none, 1) == 18);
}

TEST(the_cubic_meets_both_frames) {
  gr::SpanSides sides;
  sides.came = 1.0f;
  sides.goes = 9.0f;
  CHECK(gr::curve_value(5, 4, sides, 0) == 5);
  CHECK(gr::curve_value(5, 4, sides, 1) == 9);
}

TEST(a_stop_before_the_span_starts_it_slowly) {
  gr::SpanSides stopped;
  stopped.came = 0.0f;
  const gr::SpanSides none;
  CHECK(gr::curve_value(0, 10, stopped, 0.1f) < gr::curve_value(0, 10, none, 0.1f));
}

TEST(the_ratio_after_scales_the_arriving_pace) {
  gr::SpanSides sides;
  sides.goes = 10.0f;
  sides.k_after = 2;
  // arrive = knot(10, 10, 2) / 2 = 10 / 2, so the value at the end of the span is still the newer.
  CHECK(gr::curve_value(0, 10, sides, 1) == 10);
  CHECK(gr::curve_value(0, 10, sides, 0.5f) != 5);
}
