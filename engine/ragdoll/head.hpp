// A LIMP BODY'S HEAD, AND HOW IT TURNS: what a death camera rides. `head_bone` names the bone a
// body's head is (the bone ending at a joint called "head" or "nose", else, for a rig derived from
// a model's frames, whose joints carry no such names, the free end highest along `up`);
// `head_pose` is where on it an eye sits and how the bone has turned since death; `spin_of` is the
// body's spin about its centre of mass, the proof that a blow off the centre turns a body.
//
// ge:summary A limp body's head bone, its eye and turn since death, and the body's spin
// ge:keywords ragdoll head head_bone head_pose eye death-camera deathcam v_deathcam spin
// ge:keywords spin_of angular-velocity tumble turn-since-death
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#pragma once

#include <cstdint>

#include "core/quat.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/shapes.hpp"

namespace ge::ragdoll {

// The bone of `body` (made from `shape`) that is its head: the bone whose far end is the joint
// named "head" or "nose"; failing that, of the bones whose far end starts no other bone, the one
// whose far end is highest along `up` now. -1 for a body with no bones.
int32_t head_bone(const Shape& shape, const Body& body, const Vec3& up);

struct HeadPose {
  Vec3 eye{0, 0, 0};            // on the bone's axis, `along` of the way from its root end
  core::Quat turn{0, 0, 0, 1};  // the bone's turn since death, in the world's frame
};

// Where an eye riding bone `bone` is, and how that bone has turned since the body was made: a view
// held at death turned by `turn` turns with the head.
HeadPose head_pose(const Body& body, int32_t bone, double along = 0.8);

// The body's spin about its centre of mass, rad/s about each world axis: its angular momentum over
// its inertia, from each point's motion over the last step. Zero for a body at rest.
Vec3 spin_of(const Body& body);

}  // namespace ge::ragdoll
