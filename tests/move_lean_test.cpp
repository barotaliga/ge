// Leaning round a corner (kits/move/lean.hpp): off by default; a constant speed to the limit in
// the grow time and back in the return time; switching sides at the grow speed; the keys ignored
// while moving forward or jumping, while barred, or with both held; a wall within reach cuts the
// lean to the share of the way the box went, and a start inside something to none; the sideways
// move dropped while leaning; the eye's shift along the view's right and the roll it adds; the dip
// lowers the trace's end; and the knobs by name.
//
// ge:summary Tests: the lean's speed, limit, keys, wall cut, dropped strafe and the eye's shift
// ge:keywords test move lean leaning peek lean_moved lean-rule
// ge:keywords lean_step lean_shift lean_view_roll wall-cut knobs
// ge:skill move testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "move/box_world.hpp"
#include "move/knobs.hpp"
#include "move/lean.hpp"
#include "move/lean_rule.hpp"

namespace mv = ge::move;

namespace {

constexpr double kDt = 0.01;  // 10 ms steps: the times below are whole numbers of steps

mv::MoveSpec leaning() {
  mv::MoveSpec spec = mv::classic_arena();
  spec.lean_limit = 28;
  spec.lean_grow_time = 0.2;
  spec.lean_back_time = 0.3;
  spec.lean_box_half = 8;
  spec.lean_box_low = -7;
  spec.lean_box_high = 4;
  return spec;
}

mv::BoxWorld open_floor() {
  mv::BoxWorld w;
  mv::add_box(w, {-1000, -10, -1000}, {1000, 0, 1000});
  return w;
}

mv::MoveState standing(const mv::MoveSpec& spec, const mv::World& world) {
  return mv::stand_at(spec, world, {0, 0, 0});
}

// Steps `n` times with `cmd`, returning the last command the step saw (side dropped or not).
mv::MoveCmd lean_for(const mv::MoveSpec& spec, const mv::World& world, mv::MoveState& s,
                     const mv::MoveCmd& cmd, int n) {
  mv::MoveCmd seen = cmd;
  for (int i = 0; i < n; ++i) {
    seen = cmd;
    mv::lean_step(spec, world, s, seen, kDt);
  }
  return seen;
}

bool near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

const std::string kLook = "; read kits/move/lean.cpp (skill: move)";

}  // namespace

TEST(the_lean_is_off_by_default) {
  const mv::MoveSpec spec = mv::classic_arena();
  const mv::BoxWorld w = open_floor();
  const mv::World world = mv::as_world(w);
  mv::MoveState s = standing(spec, world);
  mv::MoveCmd cmd;
  cmd.lean = 1;
  cmd.side = 1;
  for (int i = 0; i < 50; ++i) mv::step_move(spec, world, s, cmd, kDt);
  CHECK_MSG(s.lean == 0, "a spec with no lean_limit leaned " + std::to_string(s.lean) + kLook);
}

TEST(the_lean_grows_at_a_constant_speed_to_the_limit_and_returns_in_its_own_time) {
  const mv::MoveSpec spec = leaning();
  const mv::BoxWorld w = open_floor();
  const mv::World world = mv::as_world(w);
  mv::MoveState s = standing(spec, world);
  mv::MoveCmd right;
  right.lean = 1;
  lean_for(spec, world, s, right, 10);
  CHECK_MSG(near(s.lean, 14), "half the grow time gave " + std::to_string(s.lean) + kLook);
  lean_for(spec, world, s, right, 10);
  CHECK_MSG(near(s.lean, 28), "the grow time gave " + std::to_string(s.lean) + kLook);
  lean_for(spec, world, s, right, 10);
  CHECK_MSG(near(s.lean, 28), "held past the limit: " + std::to_string(s.lean) + kLook);
  lean_for(spec, world, s, mv::MoveCmd{}, 15);
  CHECK_MSG(near(s.lean, 14), "half the return time gave " + std::to_string(s.lean) + kLook);
  lean_for(spec, world, s, mv::MoveCmd{}, 20);
  CHECK_MSG(s.lean == 0, "the return stops at upright, got " + std::to_string(s.lean) + kLook);
}

TEST(switching_sides_crosses_at_the_grow_speed) {
  const mv::MoveSpec spec = leaning();
  const mv::BoxWorld w = open_floor();
  const mv::World world = mv::as_world(w);
  mv::MoveState s = standing(spec, world);
  mv::MoveCmd right, left;
  right.lean = 1;
  left.lean = -1;
  lean_for(spec, world, s, right, 20);
  lean_for(spec, world, s, left, 20);
  CHECK_MSG(near(s.lean, 0),
            "the grow time leftward from the right limit: " + std::to_string(s.lean) + kLook);
  lean_for(spec, world, s, left, 20);
  CHECK_MSG(near(s.lean, -28), "the left limit: " + std::to_string(s.lean) + kLook);
}

TEST(the_keys_do_not_count_moving_forward_jumping_barred_or_both_held) {
  const mv::MoveSpec spec = leaning();
  const mv::BoxWorld w = open_floor();
  const mv::World world = mv::as_world(w);
  for (int which = 0; which < 4; ++which) {
    mv::MoveState s = standing(spec, world);
    mv::MoveCmd right;
    right.lean = 1;
    lean_for(spec, world, s, right, 20);
    mv::MoveCmd cmd = right;
    if (which == 0) cmd.forward = -0.5;
    if (which == 1) cmd.jump = true;
    if (which == 2) cmd.lean_barred = true;
    if (which == 3) cmd.lean = 0;
    lean_for(spec, world, s, cmd, 15);
    CHECK_MSG(near(s.lean, 14), "case " + std::to_string(which) +
                                    " should fall back at the return speed, got " +
                                    std::to_string(s.lean) + kLook);
  }
  // Crouching does not stop it.
  mv::MoveState s = standing(spec, world);
  mv::MoveCmd crouched;
  crouched.lean = -1;
  crouched.crouch = true;
  lean_for(spec, world, s, crouched, 20);
  CHECK_MSG(near(s.lean, -28), "crouched, the lean reached " + std::to_string(s.lean) + kLook);
}

TEST(a_wall_within_reach_cuts_the_lean_to_the_share_of_the_way) {
  const mv::MoveSpec spec = leaning();
  mv::BoxWorld w = open_floor();
  // At yaw 0 the view's right is +x: a wall whose face is 20 units right of the eye's line.
  mv::add_box(w, {20, 0, -100}, {40, 200, 100});
  const mv::World world = mv::as_world(w);
  mv::MoveState s = standing(spec, world);
  mv::MoveCmd right;
  right.lean = 1;
  lean_for(spec, world, s, right, 30);
  // The box's half width is 8, so the eye can come to 12 less the trace's skin.
  CHECK_MSG(s.lean > 11.9 && s.lean < 12,
            "a wall 20 out with a box 8 wide left the lean at " + std::to_string(s.lean) + kLook);
  // Leaning the other way is free.
  mv::MoveCmd left;
  left.lean = -1;
  lean_for(spec, world, s, left, 60);
  CHECK_MSG(near(s.lean, -28), "away from the wall: " + std::to_string(s.lean) + kLook);
}

TEST(a_lean_started_inside_something_is_none) {
  mv::MoveSpec spec = leaning();
  mv::BoxWorld w = open_floor();
  mv::add_box(w, {-4, 40, -4}, {4, 60, 4});  // a post through the eye's box
  const mv::World world = mv::as_world(w);
  mv::MoveState s;  // the hull is not the lean's business: only the eye's box is swept
  mv::MoveCmd right;
  right.lean = 1;
  lean_for(spec, world, s, right, 5);
  CHECK_MSG(s.lean == 0, "a box starting in solid leaned " + std::to_string(s.lean) + kLook);
}

TEST(the_sideways_move_is_dropped_while_leaning) {
  const mv::MoveSpec spec = leaning();
  const mv::BoxWorld w = open_floor();
  const mv::World world = mv::as_world(w);
  mv::MoveState s = standing(spec, world);
  mv::MoveCmd cmd;
  cmd.lean = 1;
  cmd.side = 1;
  const mv::MoveCmd seen = lean_for(spec, world, s, cmd, 5);
  CHECK_MSG(seen.side == 0, "leaning, the step still strafed" + kLook);
  const mv::Vec3 at = s.pos;
  for (int i = 0; i < 30; ++i) mv::step_move(spec, world, s, cmd, kDt);
  CHECK_MSG(std::fabs(s.pos.x - at.x) < 1e-6, "leaning with the strafe key held, the body moved " +
                                                  std::to_string(s.pos.x - at.x) + kLook);
}

TEST(the_eye_moves_along_the_views_right_and_rolls_by_its_share) {
  mv::MoveSpec spec = leaning();
  spec.lean_roll = 0.25;
  mv::MoveState s;
  s.lean = 14;
  mv::MoveCmd cmd;
  cmd.yaw = 1.5707963267948966;  // facing +x: the right is -z
  CHECK_MSG(near(mv::lean_view_roll(spec, s), 0.125), "half the limit, half the roll" + kLook);
  spec.lean_roll = 0;
  const mv::Vec3 shift = mv::lean_shift(spec, s, cmd);
  CHECK_MSG(near(shift.x, 0, 1e-9) && near(shift.y, 0) && near(shift.z, -14, 1e-9),
            "the shift facing +x was (" + std::to_string(shift.x) + ", " + std::to_string(shift.y) +
                ", " + std::to_string(shift.z) + ")" + kLook);
  spec.lean_roll = 0.25;
  const mv::Vec3 rolled = mv::lean_shift(spec, s, cmd);
  CHECK_MSG(rolled.y < 0, "a right lean's roll turns the right side down" + kLook);
  CHECK_MSG(near(std::sqrt(mv::dot(rolled, rolled)), 14, 1e-9),
            "the shift's length is the lean" + kLook);
}

TEST(the_dip_lowers_the_traces_end_below_a_ledge) {
  // A shelf whose top is just below the eye: a level trace clears it, a dipped one is cut.
  mv::MoveSpec spec = leaning();
  spec.lean_box_half = 2;
  spec.lean_box_low = -1;
  spec.lean_box_high = 1;
  mv::BoxWorld w = open_floor();
  const double eye = mv::eye_height(spec, 0);
  mv::add_box(w, {20, 0, -100}, {60, eye - 3, 100});
  const mv::World world = mv::as_world(w);
  mv::MoveCmd right;
  right.lean = 1;
  mv::MoveState level = standing(spec, world);
  lean_for(spec, world, level, right, 30);
  CHECK_MSG(near(level.lean, 28),
            "a level lean over the shelf: " + std::to_string(level.lean) + kLook);
  spec.lean_dip = 0.25;
  mv::MoveState dipped = standing(spec, world);
  lean_for(spec, world, dipped, right, 30);
  CHECK_MSG(dipped.lean < 28, "a dipped lean over the shelf was not cut" + kLook);
}

TEST(the_lean_knobs_are_set_by_name) {
  mv::MoveSpec spec;
  const char* names[] = {"leanlimit",  "leangrowtime", "leanbacktime", "leanboxhalf",
                         "leanboxlow", "leanboxhigh",  "leandip",      "leanroll"};
  for (const char* n : names) {
    CHECK_MSG(mv::find_knob(n) != nullptr, std::string("no knob ") + n + kLook);
  }
  const mv::Knob* k = mv::find_knob("leanlimit");
  if (k != nullptr) {
    mv::set_knob(spec, *k, 28);
    CHECK_MSG(spec.lean_limit == 28, "leanlimit did not set lean_limit" + kLook);
  }
}

namespace {

// The rule alone in one number type: quarters, so every sum below is exact in both.
template <class T>
void rule_in(const char* type) {
  const std::string in = std::string(" in ") + type + kLook;
  int asked = 0;
  T seen = 0;
  T share = 1;
  const auto free_share = [&](T lean) {
    ++asked;
    seen = lean;
    return share;
  };
  const auto step = [&](T lean, int side) {
    return mv::lean_moved(lean, side, T(6), T(4), T(28), free_share);
  };
  CHECK_MSG(step(T(0.25), 1) == T(6.25), "a lean right did not grow by its step" + in);
  CHECK_MSG(step(T(3), -1) == T(-3), "a lean across did not move at the same speed" + in);
  CHECK_MSG(step(T(25), 1) == T(28), "a lean right went past the limit" + in);
  CHECK_MSG(step(T(-25), -1) == T(-28), "a lean left went past the limit" + in);
  share = T(0.25);
  CHECK_MSG(step(T(-10), -1) == T(-4), "the free share did not cut the lean" + in);
  CHECK_MSG(asked == 5 && seen == T(-16), "the world was not asked once at the new lean" + in);
  share = 0;
  CHECK_MSG(step(T(20), 1) == T(0), "a share of none left a lean" + in);
  asked = 0;
  CHECK_MSG(step(T(10), 0) == T(6), "a lean right did not come back by its step" + in);
  CHECK_MSG(step(T(-10), 0) == T(-6), "a lean left did not come back by its step" + in);
  CHECK_MSG(step(T(3), 0) == T(0) && step(T(-4), 0) == T(0), "a lean passed upright" + in);
  CHECK_MSG(!std::signbit(step(T(-3), 0)), "upright from the left is not plain zero" + in);
  CHECK_MSG(asked == 0, "the world was asked with no side held" + in);
}

}  // namespace

TEST(the_rule_alone_is_the_same_in_floats_and_doubles) {
  rule_in<float>("float");
  rule_in<double>("double");
  // Nothing is widened on the way: a third of a float is a float's.
  const float third = 1.0f / 3.0f, step = 0.1f;
  const float want = (third + step) * third;
  CHECK_BITS(mv::lean_moved(third, 1, step, step, 1.0f, [&](float) { return third; }), want);
}
