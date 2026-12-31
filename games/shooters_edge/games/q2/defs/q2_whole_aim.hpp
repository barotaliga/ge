// QUAKE II'S AIM IN WHOLE DEGREES: before the game spreads a bullet or a pellet, a player's or a
// monster's, it turns the way it was aimed into a yaw and a pitch without their fractions, so the
// shot leaves up to a degree nearer due east and nearer level than the aim. A thrown grenade keeps
// its aim: only its loft and scatter are taken about the cut one. Bolts, rockets and the rail go
// straight. A host of the shared shots (q2_shots.hpp) hands these axes out as its `turned`.
//
// ge:summary The axes of an aim cut to whole degrees, as Quake II cuts a bullet's, a pellet's
// ge:keywords q2_whole_axes whole-degrees aim bullets pellets grenade off-crosshair turned aimfix
// ge:skill shooter classic
// ge:test tests/shooters_edge_q2_shots_test.cpp
#pragma once

#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/shot_axes.hpp"

namespace ge::classic {

// Looking from `from` to `to`, the fractions of a degree dropped toward 0 (toward due east and
// toward level). The angles are cut as doubles: rounded to a float first, an aim a hair short of a
// degree would keep it.
inline ShotAxes<shooter::Vec3f> q2_whole_axes(shooter::Vec3f from, shooter::Vec3f to) {
  constexpr double kDegrees = 180.0 / core::kPi;
  const shooter::Vec3f way = to - from;
  const double x = way.x, y = way.y;
  const double yaw = std::trunc(core::libm::atan2(y, x) * kDegrees);
  const double rise = core::libm::atan2(static_cast<double>(way.z), std::sqrt(x * x + y * y));
  const double pitch = std::trunc(rise * kDegrees);  // up; a view's pitch is down
  const shooter::ViewAxes a =
      shooter::angle_vectors({static_cast<float>(-pitch), static_cast<float>(yaw), 0});
  return {a.forward, a.right, a.up};
}

}  // namespace ge::classic
