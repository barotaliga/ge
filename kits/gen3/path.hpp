// A THING ON A PATH, as this technology moves one without resending it each frame: a record (the
// kind, a start time, a duration, a base and a delta) answers where the thing is at a time and
// how fast it moves there, the same for the server, the client's drawing and its prediction. The
// kinds are the kit's (`PathKind`); a game maps the numbers its records carry onto them
// (`PathKinds`) and says how strong its falls are (`PathRules`).
//
// Where (t: the whole milliseconds since the start, times 0.001):
// - still, interpolated, paused: at the base (interpolated: a client eases between what it is
//   told);
// - linear: base + delta x t; linear for a duration: the same with the time held to the end and t
//   never below 0 (at the base before the start, at the end after it);
// - sine: base + delta x sin(one turn a duration);
// - gravity: linear, falling `gravity` units a second squared on z (half of it times t squared);
//   low gravity: the same with `low_gravity`;
// - floating: linear, sinking half of `float_fall` times t on z (a steady sink, not a fall);
// - accelerate: from rest at the base to the speed |delta| over the duration along delta's way
//   (half the rate times t squared, the rate |delta| over the duration), held after the end;
//   decelerate: from |delta| to rest (t x delta less that), held after the end.
//
// How fast: zero for the resting kinds; delta for linear (and for linear for a duration until it
// ends, zero after); the sine's cosine at half its reach; delta less the fall's rate times t on z
// for gravity, low gravity and floating; for accelerate delta x t squared and for decelerate
// delta x t until the end, zero after. The last three are not the derivative of the place (kept,
// as games that use them read these numbers).
//
// A kind with no rule (`PathKind::none`: a game's number for a kind it defines and never moves)
// answers `known` false and rests at the base. Every operation is a 32-bit float one in the order
// written; a sine and a cosine are taken in double and rounded to float, a square root in float.
//
// ge:summary A thing on a path: a place and a rate at a time for each kind, a game's numbering
// ge:keywords gen3 path trajectory path_at path_rate_at linear linear-stop sine gravity
// ge:keywords low-gravity floating accelerate decelerate paused interpolated mover missile
// ge:skill gen3
// ge:test tests/gen3_path_test.cpp
#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "core/libm/libm.hpp"
#include "shooter/vec.hpp"

namespace ge::gen3 {

enum class PathKind : uint8_t {
  none,  // a number a game defines with no rule
  still,
  interpolated,
  linear,
  linear_stop,
  sine,
  gravity,
  low_gravity,
  floating,
  paused,
  accelerate,
  decelerate,
};

// A game's numbers for the kinds, in its records' order.
struct PathKinds {
  std::array<PathKind, 16> by_number{};
  int count = 0;
  PathKind of(int32_t number) const {
    return number >= 0 && number < count ? by_number[size_t(number)] : PathKind::none;
  }
};

// How strong a game's falls are, units a second squared (a floating path's sink: units a
// second, halved).
struct PathRules {
  float gravity = 800;
  float low_gravity = 240;
  float float_fall = 160;
};

struct Path {
  PathKind kind = PathKind::still;
  int32_t time = 0;      // ms: when it starts
  int32_t duration = 0;  // ms: 0 for the kinds that never stop
  shooter::Vec3f base{}, delta{};
};

// Whether `kind` has a rule (where and how fast).
inline bool path_known(PathKind kind) { return kind != PathKind::none; }

namespace path_detail {

inline float seconds(int32_t ms) { return static_cast<float>(ms) * 0.001f; }

inline float sine_angle(const Path& p, int32_t at_ms) {
  const float turns = static_cast<float>(at_ms - p.time) / static_cast<float>(p.duration);
  return turns * 3.14159265358979323846f * 2.0f;
}

// The rate a speeding or slowing path changes speed by, and its unit way.
inline float ramp(const Path& p, shooter::Vec3f& way) {
  const float dd = p.delta.x * p.delta.x + p.delta.y * p.delta.y + p.delta.z * p.delta.z;
  const float reach = std::sqrt(dd);
  way = reach != 0 ? shooter::Vec3f{p.delta.x / reach, p.delta.y / reach, p.delta.z / reach}
                   : shooter::Vec3f{};
  return reach / seconds(p.duration);
}

}  // namespace path_detail

// Where `p` is at `at_ms`.
inline shooter::Vec3f path_at(const Path& p, int32_t at_ms, const PathRules& rules = {}) {
  using path_detail::seconds;
  using shooter::mad;
  switch (p.kind) {
    case PathKind::linear:
      return mad(p.base, seconds(at_ms - p.time), p.delta);
    case PathKind::sine: {
      const float angle = path_detail::sine_angle(p, at_ms);
      return mad(p.base, static_cast<float>(core::libm::sin(static_cast<double>(angle))), p.delta);
    }
    case PathKind::linear_stop: {
      if (at_ms > p.time + p.duration) at_ms = p.time + p.duration;
      float t = seconds(at_ms - p.time);
      if (t < 0) t = 0;
      return mad(p.base, t, p.delta);
    }
    case PathKind::gravity:
    case PathKind::low_gravity: {
      const float fall = p.kind == PathKind::gravity ? rules.gravity : rules.low_gravity;
      const float t = seconds(at_ms - p.time);
      shooter::Vec3f at = mad(p.base, t, p.delta);
      at.z -= 0.5f * fall * t * t;
      return at;
    }
    case PathKind::floating: {
      const float t = seconds(at_ms - p.time);
      shooter::Vec3f at = mad(p.base, t, p.delta);
      at.z -= 0.5f * rules.float_fall * t;
      return at;
    }
    case PathKind::accelerate:
    case PathKind::decelerate: {
      if (at_ms > p.time + p.duration) at_ms = p.time + p.duration;
      const float t = seconds(at_ms - p.time);
      shooter::Vec3f way;
      const float rate = path_detail::ramp(p, way);
      const float half = rate * 0.5f * t * t;
      if (p.kind == PathKind::accelerate) return mad(p.base, half, way);
      return mad(mad(p.base, t, p.delta), -half, way);
    }
    default:  // none, still, interpolated, paused
      return p.base;
  }
}

// How fast `p` moves at `at_ms`, units a second.
inline shooter::Vec3f path_rate_at(const Path& p, int32_t at_ms, const PathRules& rules = {}) {
  using path_detail::seconds;
  switch (p.kind) {
    case PathKind::linear:
      return p.delta;
    case PathKind::sine: {
      float phase = static_cast<float>(
          core::libm::cos(static_cast<double>(path_detail::sine_angle(p, at_ms))));
      phase *= 0.5f;
      return p.delta * phase;
    }
    case PathKind::linear_stop:
      if (at_ms > p.time + p.duration) return {};
      return p.delta;
    case PathKind::gravity:
    case PathKind::low_gravity:
    case PathKind::floating: {
      const float fall = p.kind == PathKind::gravity       ? rules.gravity
                         : p.kind == PathKind::low_gravity ? rules.low_gravity
                                                           : rules.float_fall;
      const float t = seconds(at_ms - p.time);
      shooter::Vec3f v = p.delta;
      v.z -= fall * t;
      return v;
    }
    case PathKind::accelerate:
    case PathKind::decelerate: {
      if (at_ms > p.time + p.duration) return {};
      const float t = seconds(at_ms - p.time);
      return p.kind == PathKind::accelerate ? p.delta * (t * t) : p.delta * t;
    }
    default:
      return {};
  }
}

}  // namespace ge::gen3
