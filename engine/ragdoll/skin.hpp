// A MESH CARRIED BY A LIMP BODY: every vertex of the creature's mesh, as it stood at death, bound
// to the bone of the body nearest it (and, near a joint, to the next bone there as well, blended
// by how near each is, so a knee bends as a knee and does not crease), in that bone's own frame;
// given the mesh's triangles, each vertex's bones are then smoothed with those of the skin round
// it (measured along the skin, a fifth of the body's height), so skin joining two parts the body
// keeps apart (a hand on the hip) follows both and stretches rather than tears; then posed each
// frame from where the body's points are, each vertex from up to four bones. The frame of a bone is
// its axis and its front fin, so it carries the bone's turn as well as its direction. Normals turn
// the same way.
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

// The bones a vertex follows, at most.
inline constexpr int32_t kSkinBones = 4;

// A vertex's bones, the heaviest first, and its place and normal in each one's frame.
struct Bound {
  int32_t count = 1;
  uint8_t bone[kSkinBones] = {0, 0, 0, 0};
  double weight[kSkinBones] = {1, 0, 0, 0};  // summing to 1
  Vec3 local[kSkinBones]{};
  Vec3 normal[kSkinBones]{};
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
// `triangles` (three indices into `verts` each, or empty) smooth the bones' shares along the mesh's
// edges, so a triangle joining two parts the body keeps apart follows both rather than tearing.
Skin bind_skin(const Body& body, std::span<const Vec3> verts, std::span<const Vec3> normals,
               std::span<const uint32_t> triangles = {});

// The mesh bound with each vertex's bone given (`bone`, one a vertex: a rig's part membership)
// rather than guessed, blended with the bones round it along the skin within `smooth` of the body's
// height (0, or no triangles: each vertex its own bone alone); `by_area`, the blend weighs each
// place by the skin round it rather than by its vertices (a fine head beside a coarse chest).
Skin bind_skin_bones(const Body& body, std::span<const uint8_t> bone, std::span<const Vec3> verts,
                     std::span<const Vec3> normals, std::span<const uint32_t> triangles,
                     double smooth, bool by_area = false);

// The bound mesh where the body is now: `verts` (and `normals`, when not empty) as many as bound.
void pose_skin(const Body& body, const Skin& skin, std::span<Vec3> verts, std::span<Vec3> normals);

}  // namespace ge::ragdoll
