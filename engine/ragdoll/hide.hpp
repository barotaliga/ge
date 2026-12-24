// THE SKIN ON THE BONES: which part each vertex of a creature's mesh belongs to, how it bends at
// the joints, where the parts are in any pose of the mesh, and the mesh as a corpse carries it.
//
// WHOSE A VERTEX IS. The marks say where the bones are in one pose; the creature's own frames say
// the rest. A vertex belongs to the part whose rigid motion through the frames explains its own,
// so a hand that holds a gun, a flap of a coat and a shoulder's edge go where the artist moved
// them, not where the nearest bone happens to be. Gear is taken whole: the piece of the mesh at
// its marked place. Armour lies close to hands that are not in it: a piece no limb explains as well
// as the rest of the piece does stays off that limb.
//
// HOW IT BENDS. A vertex moves with its own part, but for a band about as wide as the limb is
// thick round each joint. There it turns round the joint itself, by a share of the joint's turn
// that is a half at the seam: skin round an elbow keeps its distance from the elbow, so nothing
// collapses and nothing stretches like rubber, and both sides of a seam agree exactly, so a limb
// can come off along it.
//
// IN THE POSE IT DIED IN. The skin is tied to the parts in the creature's last frame, not in the
// marks' pose, so the moment of death shows no jump at all.
//
// ge:summary Binds a mesh to a skeleton by its frames' motion and carries it on a corpse
// ge:keywords ragdoll hide skin bind weights seam joint band pose place parts vertex owner rigid
// ge:keywords skinning kabsch frames
// ge:skill assets
// ge:test tests/ragdoll_hide_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "ragdoll/corpse.hpp"
#include "ragdoll/physique.hpp"
#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

inline constexpr uint8_t kNoJoint = 255;

// A creature's mesh: `frames` poses of `verts` points each, one after another, y up.
struct MeshFrames {
  std::span<const Vec3> at;  // frames x verts
  int32_t verts = 0, frames = 0;
  int32_t marked = 0;              // the frame the marks were made in
  std::span<const uint32_t> tris;  // three a triangle
};

struct SkinTie {
  uint8_t part = 0;
  // Up to two joints the vertex bends round, each named by the part below it, and the share of
  // the other side's turn it takes, at most a half.
  std::array<uint8_t, 2> joint{kNoJoint, kNoJoint};
  std::array<float, 2> share{0, 0};
};

struct Hide {
  Skeleton skeleton;  // in the mesh's units
  Physique physique;
  std::vector<Vec3> marked;    // the mesh in the marked pose
  std::vector<uint8_t> owner;  // the part of each vertex
  std::vector<SkinTie> tie;
  std::vector<uint32_t> weld;  // the first vertex at the same place: a skin's seams share one
  // A loose piece put away in the marked pose (a second weapon inside a chest): its number, or 0.
  std::vector<uint8_t> tucked;
  double worst = 0;  // how far a vertex is from its part's motion at most, heights
};

// `skeleton` tied to `mesh`. Once a model: a few milliseconds.
Hide make_hide(const Skeleton& skeleton, const MeshFrames& mesh);

// Where each part is when the mesh is in the pose `verts`.
void place_parts(const Hide& hide, std::span<const Vec3> verts, std::span<Placed> out);

// The skin of one corpse: every vertex in its part's frame in the pose it died in.
struct Pelt {
  std::vector<Vec3> own;                // each vertex from its part's centre, own axes
  std::array<Placed, kMostParts> died;  // the parts then
};
Pelt tie_skin(const Hide& hide, std::span<const Vec3> verts, std::span<const Placed> parts);

// The mesh as `corpse` carries it now, into `out` (a place for each vertex). Skin pressed on a
// surface lies flat against it.
void carry_skin(const Hide& hide, const Pelt& skin, const Corpse& corpse, std::span<Vec3> out);

}  // namespace ge::ragdoll
