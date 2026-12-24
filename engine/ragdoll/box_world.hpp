// A WORLD OF BOXES for bodies to fall through where no game's world is at hand (the tests,
// the engine's own lab): a floor at height 0 under an up of +y, and up to `kMaxBoxes` axis-aligned
// boxes (steps, a ledge, a wall). Its `sweep` moves a ball along a straight line and stops it at
// the first box (grown by the ball's radius) or the floor it meets, a hair off it.
//
// ge:summary A world of a floor and boxes for bodies to fall through in tests and the lab: a
// ge:summary ball's sweep
// ge:keywords ragdoll box-world boxes floor sweep ball aabb slab test-world
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "ragdoll/world.hpp"

namespace ge::ragdoll {

inline constexpr int32_t kMaxBoxes = 8;

struct Box {
  Vec3 lo, hi;
};

struct BoxWorld {
  int32_t boxes = 0;
  std::array<Box, kMaxBoxes> box{};
};

// The ball's sweep through `*static_cast<const BoxWorld*>(ctx)`.
Contact sweep_boxes(void* ctx, const Vec3& from, const Vec3& to, double radius);

// The world callback over `w` (which must outlive it).
inline World world_of(const BoxWorld& w) { return World{&sweep_boxes, const_cast<BoxWorld*>(&w)}; }

}  // namespace ge::ragdoll
