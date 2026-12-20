// The lean's step: the keys checked, the constant-speed move toward the side or back, the swept
// box that cuts it at a wall, the sideways move dropped; and the axis and roll a camera reads.
//
// ge:summary The lean's step: keys, constant-speed grow and return, the wall's cut, the eye axis
// ge:keywords move lean leaning peek lean_step lean_axis lean_shift lean_view_roll wall-cut
// ge:skill move
// ge:test tests/move_lean_test.cpp
#include "move/lean.hpp"

#include "core/libm/libm.hpp"

namespace ge::move {

namespace {

// The side the keys ask for this step: -1, 0 or +1.
double asked_side(const MoveSpec& spec, const MoveCmd& cmd) {
  if (spec.lean_limit <= 0 || cmd.lean_barred || cmd.jump || cmd.forward != 0) return 0;
  return cmd.lean > 0 ? 1.0 : (cmd.lean < 0 ? -1.0 : 0.0);
}

}  // namespace

Vec3 lean_axis(const MoveCmd& cmd, double roll) {
  const double sy = core::libm::sin(cmd.yaw), cy = core::libm::cos(cmd.yaw);
  const double sp = core::libm::sin(cmd.pitch), cp = core::libm::cos(cmd.pitch);
  const double sr = core::libm::sin(roll), cr = core::libm::cos(roll);
  const Vec3 right{cy, 0, -sy};
  const Vec3 up{-sy * sp, cp, -cy * sp};  // the view's up at this pitch
  return add(scale(right, cr), scale(up, -sr));
}

double lean_view_roll(const MoveSpec& spec, const MoveState& s) {
  if (spec.lean_limit <= 0) return 0;
  return spec.lean_roll * (s.lean / spec.lean_limit);
}

Vec3 lean_shift(const MoveSpec& spec, const MoveState& s, const MoveCmd& cmd) {
  if (s.lean == 0) return {0, 0, 0};
  return scale(lean_axis(cmd, cmd.roll + lean_view_roll(spec, s)), s.lean);
}

void lean_step(const MoveSpec& spec, const World& world, MoveState& s, MoveCmd& cmd, double dt) {
  if (spec.lean_limit <= 0 && s.lean == 0) return;
  const double limit = spec.lean_limit > 0 ? spec.lean_limit : 0;
  const double side = asked_side(spec, cmd);
  if (side != 0) {
    const double grow = spec.lean_grow_time > 0 ? dt / spec.lean_grow_time * limit : limit;
    s.lean += side * grow;
    if (s.lean > limit) s.lean = limit;
    if (s.lean < -limit) s.lean = -limit;
    // The wall's cut: a box swept from the eye toward the leaned eye.
    const Vec3 eye = add(s.pos, Vec3{0, eye_height(spec, s.crouch), 0});
    Vec3 dir;
    if (spec.lean_dip != 0) {
      dir = lean_axis(cmd, cmd.roll);
      dir.y = s.lean > 0 ? -spec.lean_dip : spec.lean_dip;
    } else {
      dir = lean_axis(cmd, cmd.roll + lean_view_roll(spec, s));
    }
    const double half = spec.lean_box_half;
    const Box box{{-half, spec.lean_box_low, -half}, {half, spec.lean_box_high, half}};
    const Hit hit = world.sweep(box, eye, add_scaled(eye, dir, s.lean));
    s.lean = hit.start_solid ? 0.0 : s.lean * hit.fraction;
  } else if (s.lean != 0) {
    const double back = spec.lean_back_time > 0 ? dt / spec.lean_back_time * limit : 1e300;
    if (s.lean > 0) {
      s.lean = s.lean > back ? s.lean - back : 0.0;
    } else {
      s.lean = -s.lean > back ? s.lean + back : 0.0;
    }
  }
  if (s.lean != 0) cmd.side = 0;
}

}  // namespace ge::move
