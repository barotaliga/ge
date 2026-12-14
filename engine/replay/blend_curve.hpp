// THE NUMBERS OF DRAWING BETWEEN FRAMES: how two angles meet the short way round, and the cubic
// a value rides through two frames when the frames either side give it its pace, so a recording's
// moves keep an even speed across frame boundaries (docs/replays.md § Drawing between frames).
// Everything is in single-precision floats, in a fixed order, so a picture repeats to the bit.
//
// THE CUBIC: over one span a value goes `move` (newer minus older). It leaves the older frame at a
// pace set by the span before (`came`, its length against this one's as `k_before`) and arrives
// at the newer one at a pace set by the span after (`goes`, `k_after`). A knot is the pace at a
// frame: zero where the value stops, starts or turns back; else the spans' weighted mean, held to
// three times the smaller of the two moves. Without a span either side its pace is `move`.
//
// ge:summary Drawing between frames, the numbers: angles the short way, knots and the cubic
// ge:keywords replay blend interpolate between frames angle short-way turn knot pace cubic hermite
// ge:keywords curve lerp smoothing float
// ge:skill replay
// ge:test tests/replay_blend_curve_test.cpp
#pragma once

#include <optional>

namespace ge::replay {

// The turn from angle `a` to angle `b`, degrees, folded into -180..180 the way the frames meet
// (exactly half a turn goes back the other way from `a`'s side).
float turn_between(float a, float b);

// Angle `a` turned toward `b` by `f` of the short way.
float angle_toward(float a, float b, float f);

// The pace at a frame from the move into it (scaled by `k`) and the move out of it.
float knot_pace(float came, float goes, float k);

// What a value is beside its span: the move into the older frame and its span ratio, the move out
// of the newer one and its ratio. A side the frames do not give is empty.
struct SpanSides {
  std::optional<float> came;
  float k_before = 1;
  std::optional<float> goes;
  float k_after = 1;
};

// The value `f` (0..1) of the way from `older` across `move`, on the cubic the sides shape.
float curve_value(float older, float move, const SpanSides& sides, float f);

}  // namespace ge::replay
