// MARKS FOR A HUMAN NOBODY MARKED. A player model someone made and shared has no marks file, and
// needs none when it is built like a person: how its frames move its mesh shows which skin goes
// together and what point each two pieces turn about (part_tree.hpp), and a body stands in that
// tree for all to see. Two chains reach the ground: the legs. They meet at the pelvis; from there
// one way leads up to the head, and two more leave it for the hands. The joints on the way are
// written down as marks, the same as a marks file read. A joint the frames never bend (a stiff
// ankle, a wrist) is put where a person's is. What a player carries is a mesh of its own, so a
// drafted body has no gear. A creature not built like a person is not drafted: mark it by hand.
//
// ge:summary Marks drafted for a human model that has none, from its mesh and frames
// ge:keywords ragdoll draft draft_human marks auto fallback player model human skeleton joints
// ge:keywords tree chain legs arms label
// ge:skill assets
// ge:test tests/ragdoll_marks_test.cpp
#pragma once

#include "ragdoll/hide.hpp"
#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

// Joints the game knows by itself, in the marked frame: a player built of a mesh for the legs, one
// for the trunk and one for the head is hung together at them.
struct DraftKnown {
  const Vec3* waist = nullptr;
  const Vec3* nape = nullptr;
};

// The skeleton of the human `mesh` (y up, facing `forward`, standing in its marked frame).
// False, `out` untouched, when it is not built like one. A tenth of a second or two: once a model,
// off the frame.
bool draft_human(const MeshFrames& mesh, const Vec3& forward, Skeleton& out,
                 const DraftKnown& known = {});

}  // namespace ge::ragdoll
