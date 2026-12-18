// JOINT LIMITS: how far a limp body's joints let a bone swing and twist. Every bone keeps an
// ORIENTATION: the turn that carries its frame in the REST SPACE (the unit box a built-in shape is
// laid out in, or a derived rig's first frame) to where it lies now. The turn of a child bone
// against its parent's, both read in the rest space, is split in two:
//
// - the SWING: where the child's rest direction (`JointLimit::axis`) points now, as a vector across
//   the joint's CENTRE (the rest direction itself, or for a derived limb the parent's own direction
//   through the joint: the limb straight): its angle from the centre, toward where it leans. The
//   vector's two parts, along `bend` and along `across` (centre x bend), lie inside an ellipse in each
//   quarter, its half-axes the four `swing` bounds: a knee folds 145 degrees back and 3 forward, a
//   hip swings a leg far forward and little back, a neck nods 60 degrees.
// - the TWIST: the turn left about the child's own length, held in [`twist_lo`, `twist_hi`]: a head
//   turns no more than 90 degrees each way, a knee barely twists at all.
//
// Each limit is read from the MIDDLE of its range: `make_limits` moves `centre`, `bend` and
// `across` to the lean halfway between the stops, so the ellipse is symmetric and the twist is read
// against a direction the joint never folds far from (read against the rest direction, a knee
// folded 150 degrees would have its twist swing wildly with every small move).
//
// Held each pass of the solve (`hold_limits`): a joint past its bounds is brought to the nearest
// point of its ellipse and its twist range. The limb below the joint and the rest of the body turn
// against each other about their own centres of mass, shared by inertia, and slide back together
// at the joint: no momentum and no spin is made, and only the step's own swing past the stop is
// taken out of the motion, so a stop never pumps energy in. A joint whose child bone lies on the
// world is left to the world; one whose parent lies on it turns the limb alone about the joint.
// Bounds are widened at death to take in the pose the body died in, so nothing is thrown into place.
//
// A built-in shape's bones are given orientations at death by `orient_bones`: the body's frame
// (`Fit::up`, `Fit::forward`) turns the box, and each bone down the tree takes its parent's
// orientation and the least turn onto its own direction (no twist: a fit from joints alone cannot
// see one). A derived rig knows every part's turn from its rest (`fit_rig` sets `Fit::oriented`).
//
// ge:summary Ragdoll joint limits: swing ellipses and twist ranges per joint, bone orientations
// ge:keywords ragdoll joint limit swing twist cone hinge one-way knee elbow neck anatomy
// ge:keywords swing-twist orientation rest-space hold_limits joint_angles orient_bones past_bound
// ge:skill assets
// ge:test tests/ragdoll_limits_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "core/quat.hpp"
#include "ragdoll/shapes.hpp"

namespace ge::ragdoll {

struct Body;

// A joint's limit as a body holds it: radians, rest-space directions.
struct JointLimit {
  uint8_t parent = 0, child = 0;  // bones
  uint8_t joint = 0;              // the point they share
  core::Vec3 axis{0, -1, 0}, centre{0, -1, 0}, bend{0, 0, 1}, across{1, 0, 0};
  std::array<double, 4> swing{};  // toward +bend, -bend, +across, -across
  double twist_lo = 0, twist_hi = 0;
  // The middle of the range as the shape gave it (its lean from the given centre along the given
  // bend and across): `centre`, `bend` and `across` are moved there, so the swing is read from it.
  double mid_bend = 0, mid_across = 0;
};

// Where a joint stands, in degrees: the swing's angle in all, its parts along `bend` and `across`,
// and the twist.
struct JointAngles {
  double swing = 0, bend = 0, across = 0, twist = 0;
};

// The least turn carrying unit `from` onto unit `to`; half a turn about `fallback` (unit, at right
// angles to `from`) when they point opposite ways.
core::Quat turn_between(const core::Vec3& from, const core::Vec3& to,
                        const core::Vec3& fallback);

// The turn of `rel` (a child's orientation in its parent's, rest space): where it points the
// child's `axis`, its swing from `centre` along `bend` and `across` (both at right angles to
// `centre`), and its twist about `axis`; degrees.
JointAngles angles_of(const core::Quat& rel, const core::Vec3& axis, const core::Vec3& centre,
                      const core::Vec3& bend, const core::Vec3& across);

// Every bone's orientation at death for a built-in `shape` fitted as `fit` (see above).
std::array<core::Quat, kMaxBones> orient_bones(const Shape& shape, const Fit& fit);

// The body's limits from `shape`'s (its non-rigid ones), widened to take in the pose at death.
void make_limits(Body& body, const Shape& shape);

// One pass over every limit (called by the body's solve): true when it turned a bone.
bool hold_limits(Body& body);

// Where limit `k` of `body` stands now, its swing's parts from the centre the shape gave (the
// middle's lean added back: exact along either part alone).
JointAngles joint_angles(const Body& body, int32_t k);

// How far outside its bounds limit `k` stands now, in degrees (0 inside): the worst of the swing's
// overshoot past its ellipse along its own lean and the twist's past its range.
double past_bound(const Body& body, int32_t k);

}  // namespace ge::ragdoll
