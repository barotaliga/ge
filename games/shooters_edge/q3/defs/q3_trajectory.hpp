// QUAKE III ARENA'S TRAJECTORIES, WORKED OUT: where a thing on a `Q3Trajectory` (q3_state.hpp) is
// at a time, and how fast it moves there. The server, the client's drawing and its prediction all
// ask the same two questions of the same record, so a missile, a mover or a dropped item is at
// the same place for each of them without being resent every frame.
//
// Every operation is a 32-bit float one in the order written; a sine and a cosine are taken in
// double and rounded to float. Times are milliseconds.
//
// - `q3_at`: stationary and interpolated rest at `base`; linear is `base + delta × seconds`; a
//   linear stop runs from `time` for `duration` and rests at its end (and at `base` before its
//   start); a sine swings `delta` each way round `base`, one turn a `duration`; gravity is linear
//   and falls by 800 units a second squared.
// - `q3_rate_at`: the velocity there: zero, `delta`, zero once a linear stop has run out, the
//   sine's cosine at half reach, `delta` less 800 a second.
//
// ge:summary Quake III Arena's trajectories worked out: a place and a rate at a time
// ge:keywords q3 q3-trajectory trajectory evaluate linear linear-stop sine gravity missile-path
// ge:keywords mover-path q3_at q3_rate_at
// ge:skill classic shooter
// ge:test tests/classic_q3_arms_test.cpp
#pragma once

#include "shooters_edge/q3/defs/q3_built.hpp"

#include <cstdint>

#include "core/libm/libm.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"

namespace ge::classic {

// What a gravity trajectory falls by, units a second squared, whatever the map's gravity is.
inline constexpr float kQ3TrajectoryGravity = 800;

// A state's three floats as a vector, and back.
inline ge::shooter::Vec3f q3_vec(const float a[3]) { return {a[0], a[1], a[2]}; }
inline void q3_put(float a[3], ge::shooter::Vec3f v) {
  a[0] = v.x;
  a[1] = v.y;
  a[2] = v.z;
}

// Where `tr` is at `at_ms`.
inline ge::shooter::Vec3f q3_at(const Q3Trajectory& tr, int32_t at_ms) {
  using ge::shooter::mad;
  const ge::shooter::Vec3f base = q3_vec(tr.base), delta = q3_vec(tr.delta);
  switch (tr.kind) {
    case kQ3TrLinear:
      return mad(base, static_cast<float>(at_ms - tr.time) * 0.001f, delta);
    case kQ3TrSine: {
      const float turns = static_cast<float>(at_ms - tr.time) / static_cast<float>(tr.duration);
      const float angle = turns * 3.14159265358979323846f * 2.0f;
      return mad(base, static_cast<float>(core::libm::sin(static_cast<double>(angle))), delta);
    }
    case kQ3TrLinearStop: {
      if (at_ms > tr.time + tr.duration) at_ms = tr.time + tr.duration;
      float seconds = static_cast<float>(at_ms - tr.time) * 0.001f;
      if (seconds < 0) seconds = 0;
      return mad(base, seconds, delta);
    }
    case kQ3TrGravity: {
      const float seconds = static_cast<float>(at_ms - tr.time) * 0.001f;
      ge::shooter::Vec3f p = mad(base, seconds, delta);
      p.z -= 0.5f * kQ3TrajectoryGravity * seconds * seconds;
      return p;
    }
    default:  // stationary, interpolated
      return base;
  }
}

// How fast `tr` moves at `at_ms`, units a second.
inline ge::shooter::Vec3f q3_rate_at(const Q3Trajectory& tr, int32_t at_ms) {
  const ge::shooter::Vec3f delta = q3_vec(tr.delta);
  switch (tr.kind) {
    case kQ3TrLinear:
      return delta;
    case kQ3TrSine: {
      const float turns = static_cast<float>(at_ms - tr.time) / static_cast<float>(tr.duration);
      const float angle = turns * 3.14159265358979323846f * 2.0f;
      float phase = static_cast<float>(core::libm::cos(static_cast<double>(angle)));
      phase *= 0.5f;
      return delta * phase;
    }
    case kQ3TrLinearStop:
      if (at_ms > tr.time + tr.duration) return {};
      return delta;
    case kQ3TrGravity: {
      const float seconds = static_cast<float>(at_ms - tr.time) * 0.001f;
      ge::shooter::Vec3f v = delta;
      v.z -= kQ3TrajectoryGravity * seconds;
      return v;
    }
    default:
      return {};
  }
}

}  // namespace ge::classic
