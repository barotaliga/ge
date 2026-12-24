// THE WORLD A BODY FALLS THROUGH, as the game answers it: one callback that moves a ball from a
// place to a place and says where it stops. Unit-free: places are in the game's own units.
// `box_world.hpp` is one made of boxes, for tests and labs.
//
// ge:summary The world a falling body meets: the game's sweep of a ball and what it touched
// ge:keywords ragdoll world contact sweep ball collision callback plane normal
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include "core/quat.hpp"

namespace ge::ragdoll {

using Vec3 = core::Vec3;

// What a ball meets on its way: `hit` false when it got all the way.
struct Contact {
  bool hit = false;
  Vec3 at{0, 0, 0};      // where it stopped, already off the surface by its radius
  Vec3 normal{0, 1, 0};  // the surface's normal, unit
};

// `sweep(ctx, from, to, radius)` moves a ball of `radius` from `from` toward `to` and answers where
// it stops. A null `sweep` is empty space.
struct World {
  Contact (*sweep)(void* ctx, const Vec3& from, const Vec3& to, double radius) = nullptr;
  void* ctx = nullptr;
};

}  // namespace ge::ragdoll
