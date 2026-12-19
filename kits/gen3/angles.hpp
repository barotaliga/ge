// A direction as view angles, as this generation's games and bots turn one into the other: pitch
// up negative, yaw from +x toward +y, each from 0 up to a whole turn, roll 0; straight up or down
// has yaw 0 and pitch a quarter or three quarters of a turn; along y exactly a quarter or three.
//
// ge:summary A direction as pitch, yaw and roll in degrees, and its yaw alone
// ge:keywords angles to-angles yaw-of direction pitch yaw heading view-angles
// ge:skill gen3
// ge:test tests/gen3_aas_test.cpp
#pragma once

#include "core/libm/libm.hpp"
#include "shooter/vec.hpp"

namespace ge::gen3 {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTurn = 360.0f, kQuarterTurn = kTurn / 4;

namespace angles_detail {

// The angle whose tangent is a / b, in degrees.
inline float degrees(float a, float b) {
  const auto radians =
      static_cast<float>(core::libm::atan2(static_cast<double>(a), static_cast<double>(b)));
  return radians * (kTurn / 2) / kPi;
}

// The heading of (x, y), not both 0: 0 along x, turning toward y, from 0 up to a whole turn.
inline float heading(float x, float y) {
  const float a = x != 0 ? degrees(y, x) : y > 0 ? kQuarterTurn : 3 * kQuarterTurn;
  return a < 0 ? a + kTurn : a;
}

}  // namespace angles_detail

// A direction as pitch, yaw, roll in degrees.
inline ge::shooter::Vec3f to_angles(ge::shooter::Vec3f v) {
  namespace d = angles_detail;
  if (v.x == 0 && v.y == 0) return {v.z > 0 ? -kQuarterTurn : -3 * kQuarterTurn, 0, 0};
  const float level = ge::shooter::root_of(v.x * v.x + v.y * v.y);
  const float pitch = d::degrees(v.z, level);
  return {-(pitch < 0 ? pitch + kTurn : pitch), d::heading(v.x, v.y), 0};
}

// The yaw of a direction (0 for one straight up or down).
inline float yaw_of(ge::shooter::Vec3f v) {
  return v.x == 0 && v.y == 0 ? 0 : angles_detail::heading(v.x, v.y);
}

}  // namespace ge::gen3
