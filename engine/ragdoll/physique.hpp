// A SKELETON WITH FLESH ON IT: every part as a solid body with a place, a size, a weight, an
// inertia, a joint to its parent and the balls it touches the world with, measured once a model
// off its marks and its mesh. A corpse (engine/ragdoll/corpse.hpp) is a pose of this.
//
// The whole body weighs 1, so an impulse is the speed it gives the body as a whole: a game's
// knockback goes in as it is. A part's weight is its volume's share, heavier for metal.
//
// ge:summary Each part of a creature as a solid: size, weight, inertia, joint and contact balls
// ge:keywords ragdoll physique rigid-body mass inertia joint frame half-extents balls capsule
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "core/quat.hpp"
#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

using core::Quat;

inline constexpr int32_t kPartBalls = 4;

struct Solid {
  int32_t parent = -1;
  PartKind kind = PartKind::body;
  Tissue tissue = Tissue::flesh;
  int32_t side = 0;
  Quat bind_q{0, 0, 0, 1};  // the part's frame in the marked pose
  Vec3 bind_p{0, 0, 0};     // its centre of mass there
  Vec3 half{0, 0, 0};       // half its size along its own axes (y along the bone)
  double mass = 0, inv_mass = 0;
  Vec3 inertia{0, 0, 0}, inv_inertia{0, 0, 0};
  Vec3 at_parent{0, 0, 0}, at_self{0, 0, 0};  // the joint, from each centre in its own frame
  Quat neutral{0, 0, 0, 1};                   // this frame in the parent's, at angle 0
  std::array<double, 3> lo{}, hi{};           // radians: flex, side, twist
  double muscle = 0;    // the most its muscles turn the joint, share of weight x height
  double strength = 0;  // the impulse its joint takes before it tears, heights/s x body mass
  double loose = 1;
  int32_t balls = 0;
  std::array<Vec3, kPartBalls> ball{};  // from the centre, own frame
  double ball_r = 0;
  double reach = 0;  // a ball round the centre that holds the whole part
};

struct Physique {
  int32_t parts = 0;
  double height = 0;   // the standing body's, world units
  bool stands = true;  // like a man, on two legs
  std::array<Solid, kMostParts> part;
};

// `skeleton` (its points already in the mesh's units, see `scaled_to`) fitted to `skin`, points
// spread over the creature's surface in the marked pose, y up; `owner[k]` is the part point k
// covers. With no points the marks' own radii are used.
Physique make_physique(const Skeleton& skeleton, std::span<const Vec3> skin,
                       std::span<const uint8_t> owner);

// The skeleton's points moved into the units of a mesh `mesh_height` tall in the marked pose.
Skeleton scaled_to(const Skeleton& skeleton, double mesh_height);

// Each part's frame in the marked pose: y along the bone, x its bending axis.
void bind_frames(const Skeleton& skeleton, std::span<Quat> out);

}  // namespace ge::ragdoll
