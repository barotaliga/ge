// The pieces of `derive_rig` the anatomical skeleton (`anatomy.cpp`) shares: the point two parts
// carry alike over the frames, how far and to which side the frames bend a joint, and the ties
// across parts the tree does not join. Internal to engine/ragdoll.
//
// ge:summary Shared pieces of the ragdoll rig derivation: joint points, bends, ties
// ge:keywords ragdoll derive shared_point bend_of rig_ties joint pivot fold hinge ties
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "ragdoll/derive.hpp"

namespace ge::ragdoll {

// The point two parts carry alike over the frames (least squares over their rigid motions, one
// motion a frame each), pulled toward `near` by `pull_share` of the system's mean diagonal: a joint
// the frames never bend sits at `near`. `rms` is what is left a frame, in the frames' units.
struct SharedPoint {
  Vec3 at{0, 0, 0};
  double rms = 0;
};
SharedPoint shared_point(std::span<const Motion> a, std::span<const Motion> b, const Vec3& near,
                         double pull_share = 1e-3);

// How the frames bend the joint `j` between a parent bone (far end `pf`) and a child (far end
// `cf`): the fewest and most degrees between the far ends (180 straight), and whether every frame
// that bends it at all leans the child's far end off the parent's line to one side (`fold`, the sum
// of the leans in the parent's rest; `one_side` when it also bends far enough to be a hinge).
// `joint_in(j, k)` is joint `j` in frame `k`; `parent` the parent part's motion a frame.
struct Bend {
  double fewest_deg = 180, most_deg = 0;
  Vec3 fold{0, 0, 0};
  bool one_side = false;
};
Bend bend_of(int32_t frames, const std::function<Vec3(int32_t, int32_t)>& joint_in,
             std::span<const Motion> parent, const Vec3& rest_j, const Vec3& rest_pf, int32_t j,
             int32_t pf, int32_t cf);

// For every two parts the mesh joins but the tree (`parent`) does not, the longest edge between
// them and the range of lengths the frames read (`frames`: their indices) give it, widened.
std::vector<Rig::Tie> rig_ties(const Animation& anim, std::span<const int32_t> frames,
                               std::span<const uint8_t> part, std::span<const Vec3> rest,
                               std::span<const int32_t> parent);

}  // namespace ge::ragdoll
