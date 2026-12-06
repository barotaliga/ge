// A MESH CARRIED BY A LIMP BODY: every vertex of the creature's mesh, as it stood at death, bound
// to the bone of the body nearest it (and, near a joint, to the next bone there as well, blended
// by how near each is, so a knee bends as a knee and does not crease), in that bone's own frame;
// then posed each frame from where the body's points are. The frame of a bone is its axis and
// its front fin, so it carries the bone's turn as well as its direction. Normals turn the same
// way.
//
// ge:summary A mesh bound to a limp body's bones at death and posed from the body each frame
// ge:keywords ragdoll skin bind bind_skin pose_skin vertices normals blend bone-frame mesh
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "ragdoll/body.hpp"

namespace ge::ragdoll {

struct Bound {
  uint8_t bone[2] = {0, 0};
  double weight = 1;  // of bone[0]; bone[1] has the rest
  Vec3 local[2]{};
  Vec3 normal[2]{};
};

struct Skin {
  std::vector<Bound> verts;
};

// A bone's frame: its first end, its axis (unit), its front (unit, at right angles to the axis)
// and its side.
struct BoneFrame {
  Vec3 origin, axis, front, side;
};
BoneFrame bone_frame(const Body& body, int32_t bone);

// The mesh `verts` (with `normals`, the same count, or empty) bound to `body` as it is now.
Skin bind_skin(const Body& body, std::span<const Vec3> verts, std::span<const Vec3> normals);

// The bound mesh where the body is now: `verts` (and `normals`, when not empty) as many as bound.
void pose_skin(const Body& body, const Skin& skin, std::span<Vec3> verts, std::span<Vec3> normals);

}  // namespace ge::ragdoll
