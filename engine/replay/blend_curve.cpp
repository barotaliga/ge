// The numbers of drawing between frames (blend_curve.hpp): the short turn, the knot and the cubic.
//
// ge:summary Drawing between frames: the short turn, knots, the cubic
// ge:keywords replay blend turn knot cubic curve
// ge:skill replay
// ge:test tests/replay_blend_curve_test.cpp
#include "replay/blend_curve.hpp"

#include <algorithm>

namespace ge::replay {

float turn_between(float a, float b) {
  // The nearest whole number of turns comes off; a half turn rounds away from zero.
  const float turns = (b - a) / 360.0f;
  const int whole = static_cast<int>(turns + (turns < 0.0f ? -0.5f : 0.5f));
  return (b - a) - 360.0f * static_cast<float>(whole);
}

float angle_toward(float a, float b, float f) { return a + f * turn_between(a, b); }

float knot_pace(float came, float goes, float k) {
  const float in = came * k;
  if (!(in * goes > 0.0f)) return 0.0f;  // a stop, a start or a turn back
  // Both paces point one way: fold them to positive, take the least of three, unfold.
  const float way = goes > 0.0f ? 1.0f : -1.0f;
  const float before = way * in;
  const float after = way * goes;
  return way * std::min({(k * before + after) / (k + 1.0f), 3.0f * before, 3.0f * after});
}

float curve_value(float older, float move, const SpanSides& sides, float f) {
  const float leave = sides.came ? knot_pace(*sides.came, move, sides.k_before) : move;
  const float arrive =
      sides.goes ? knot_pace(move, *sides.goes, sides.k_after) / sides.k_after : move;
  const float f2 = f * f;
  const float f3 = f2 * f;
  return older + leave * (f3 - 2.0f * f2 + f) + move * (3.0f * f2 - 2.0f * f3) + arrive * (f3 - f2);
}

}  // namespace ge::replay
