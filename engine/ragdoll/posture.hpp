// A LIVING BODY BENT BY HAND: any frame of a creature's mesh with an elbow bent more, an arm
// raised, a head turned down or grown to twice its size, on top of whatever its animation does
// there. The same skeleton and skin a corpse is carried by (ragdoll/hide.hpp), with no physics: a
// joint is turned, what hangs on it follows, and the skin round the joint bends as it does on a
// corpse. With nothing bent every vertex is where the frame has it, to the last bit.
//
// A joint goes no further than such a joint goes (its range in the marks), or than the animation
// already has it. Nothing else answers: a hand lifted off a rifle leaves the other hand holding
// it, and a bent knee lifts the foot.
//
// ge:summary A frame of a mesh with joints bent and parts resized over its animation
// ge:keywords posture bend elbow knee arm raise head size big-head joint limb pose film bent
// ge:skill assets
// ge:test tests/ragdoll_posture_test.cpp
#pragma once

#include <span>

#include "ragdoll/hide.hpp"

namespace ge::ragdoll {

struct Bent {
  PartKind part = PartKind::head;  // the joint is the one it hangs on its parent by
  int32_t side = 0;                // +1 the body's left, -1 its right, 0 every one of the kind
  // Radians more than the animation has it. `flex`: the way such a joint bends (an elbow shut, an
  // arm up in front, a knee back, a head down); `away` out to its side; `twist` about the bone.
  double flex = 0, away = 0, twist = 0;
  double size = 1;  // it and what hangs on it, about the joint
};

// The frame `verts` with `bent` on it, into `out`. `normals` may be empty; else they turn with the
// skin, into `normals_out`. False when nothing was bent: `out` is then the frame.
bool bend_body(const Hide& hide, std::span<const Bent> bent, std::span<const Vec3> verts,
               std::span<Vec3> out, std::span<const Vec3> normals = {},
               std::span<Vec3> normals_out = {});

// Whether the body has such a part to bend.
bool bends(const Skeleton& skeleton, const Bent& bent);

}  // namespace ge::ragdoll
