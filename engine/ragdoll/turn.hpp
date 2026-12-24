// SMALL TURNS: a rotation as the vector it turns round times its angle, and back, and a joint's
// turn split into the three angles its ranges are written in. Internal to the limp body's solver
// and the muscles.
//
// ge:summary Rotations as turn vectors, and a joint's flex, side and twist angles
// ge:keywords ragdoll rotation-vector quaternion swing twist joint angles exponential map
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/quat.hpp"
#include "detail/vec.hpp"

namespace ge::ragdoll {

using core::Quat;
using detail::Vec3;

inline Vec3 turn_vec(const Quat& q, const Vec3& v) {
  const core::Vec3 r = core::rotate(q, core::Vec3{v.x, v.y, v.z});
  return {r.x, r.y, r.z};
}
inline Vec3 unturn_vec(const Quat& q, const Vec3& v) {
  const core::Vec3 r = core::unrotate(q, core::Vec3{v.x, v.y, v.z});
  return {r.x, r.y, r.z};
}
inline Quat inverse(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }

// The shortest turn `q` makes, as axis x angle.
inline Vec3 turn_of(const Quat& q) {
  const double flip = q.w < 0 ? -1.0 : 1.0;
  const double s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
  if (s < 1e-9) return {2 * flip * q.x, 2 * flip * q.y, 2 * flip * q.z};
  const double k = flip * 2 * core::libm::atan2(s, flip * q.w) / s;
  return {q.x * k, q.y * k, q.z * k};
}

inline Quat quat_of(const Vec3& turn) {
  const double a = std::sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z);
  if (a < 1e-9) {
    Quat q{turn.x * 0.5, turn.y * 0.5, turn.z * 0.5, 1};
    return core::normalize(q);
  }
  return core::from_axis_angle(turn.x / a, turn.y / a, turn.z / a, a);
}

// `q` turned by the small world turn `t`, to first order and normalised.
inline Quat nudged(const Quat& q, const Vec3& t) {
  const Quat d = core::multiply(Quat{t.x, t.y, t.z, 0}, q);
  Quat r{q.x + 0.5 * d.x, q.y + 0.5 * d.y, q.z + 0.5 * d.z, q.w + 0.5 * d.w};
  return core::normalize(r);
}

// The turn that takes the unit vector `a` to the unit vector `b` the short way.
inline Quat quat_between(const Vec3& a, const Vec3& b) {
  const double d = detail::dot(a, b);
  if (d < -0.999999) {
    const Vec3 p = detail::any_perpendicular(a);
    return {p.x, p.y, p.z, 0};
  }
  const Vec3 c = detail::cross(a, b);
  Quat q{c.x, c.y, c.z, 1 + d};
  return core::normalize(q);
}

// A joint's turn from its neutral as {flex round x, side round z, twist round y}, radians: the
// twist about the bone first, then the swing.
inline std::array<double, 3> joint_angles(const Quat& r) {
  Quat twist{0, r.y, 0, r.w};
  if (twist.y * twist.y + twist.w * twist.w < 1e-12) twist = {0, 0, 0, 1};
  core::normalize(twist);
  const Vec3 swing = turn_of(core::multiply(r, inverse(twist)));
  return {swing.x, swing.z, turn_of(twist).y};
}
inline Quat joint_turn(const std::array<double, 3>& a) {
  return core::multiply(quat_of({a[0], 0, a[1]}), quat_of({0, a[2], 0}));
}

}  // namespace ge::ragdoll
