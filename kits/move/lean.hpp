// LEANING ROUND A CORNER: the eye tilts sideways while the body stays put, so a player can look
// past a wall's edge without stepping out. Off unless a game sets `lean_limit` (spec.hpp).
//
// - **The keys** (`MoveCmd::lean`: -1 left, +1 right) count only while the stick asks for no move
//   forward or back and no jump; crouching is allowed. A game's own reasons (a mounted gun, a
//   weapon firing) bar it through `lean_barred`, which counts as no key.
// - **The lean moves at a constant speed**, no easing: toward the side asked by the limit over
//   `lean_grow_time` a second, then held to the limit (switching sides goes across at the same
//   speed); with no key back toward upright by the limit over `lean_back_time`, stopping there.
//   Nothing else changes the limit: not the stance, the speed or the ground. The rule itself is
//   `lean_moved` (lean_rule.hpp), for a game whose body is in its own types.
// - **The wall shortens it.** While a key counts, a box (`lean_box_half`, `lean_box_low`,
//   `lean_box_high` about the eye) is swept from the eye toward the leaned point, and the lean is
//   cut to the share of the way it went (none when it starts inside something). The way is the
//   view's right (`lean_axis`), turned down by `lean_dip` per unit on either side when set.
// - **While leaning the body does not strafe**: the step drops the command's sideways part.
//   The hull is never changed.
// - **What a camera reads** (`lean_shift`, `lean_view_roll`): the eye moved by the lean along the
//   view's right, turned by the view's roll plus `lean_roll` times the lean's share of the limit.
//
// ge:summary Leaning round a corner: the lean's speed and limit, the wall's cut, the eye's shift
// ge:keywords move lean leaning peek corner lean-left lean-right lean_limit lean_step lean_shift
// ge:keywords lean_view_roll lean_axis view-roll eye-shift
// ge:skill move
// ge:test tests/move_lean_test.cpp
#pragma once

#include "move/spec.hpp"
#include "move/step.hpp"
#include "move/world.hpp"

namespace ge::move {

// The lean for one step: `s.lean` moved and cut by the wall; `cmd.side` dropped while leaning.
void lean_step(const MoveSpec& spec, const World& world, MoveState& s, MoveCmd& cmd, double dt);

// The view's right (unit) at `cmd`'s heading and pitch, rolled by `roll` (right side down).
Vec3 lean_axis(const MoveCmd& cmd, double roll);
// The view's roll the lean adds (rad).
double lean_view_roll(const MoveSpec& spec, const MoveState& s);
// Where the lean puts the eye, from where it would be upright.
Vec3 lean_shift(const MoveSpec& spec, const MoveState& s, const MoveCmd& cmd);

}  // namespace ge::move
