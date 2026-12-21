// What a limp body's limbs sweep through (ragdolls.hpp): the map's point hull (Quake's family) or
// its brushes (Quake II's family), and the level ground under a figure that died on something that
// moves.
//
// ge:summary v_ragdoll: a ball swept through the map's hull or brushes for the limp bodies' limbs
// ge:keywords ragdoll sweep ragdoll_sweep limb-trace ground hull brushes
// ge:skill shooter
// ge:test tests/shooters_edge_ragdolls_test.cpp
#pragma once

#include <cstdint>

#include "brush/trace.hpp"
#include "ragdoll/body.hpp"
#include "shooter/hull.hpp"

namespace shooters_edge::client {

// A ball of `radius` from `from` to `to` through the map's point hull: the trace runs on past
// `to` by the radius, and where it meets a plane the ball stops the radius off it. A point that
// starts in solid moves freely, so a limb fitted into a wall can come out of it.
//
// A figure that died on something that moves (a lift, a bridge: the map's brush models, which the
// world's hull does not hold) lies on a level GROUND at the height its feet were, met the same way.
struct LimbSweep {
  const ge::shooter::Hull* hull = nullptr;
  ge::brush::BrushTracer* brushes = nullptr;
  uint32_t mask = 0;  // the brushes' contents that stop it
  bool ground = false;
  double ground_y = 0;
};

// The map alone, and `ge::ragdoll::World::sweep` over a `LimbSweep` (`ctx`): the map and the
// ground.
ge::ragdoll::Contact sweep_map(const LimbSweep& w, const ge::core::Vec3& from,
                               const ge::core::Vec3& to, double radius);
ge::ragdoll::Contact sweep_limb(void* ctx, const ge::core::Vec3& from, const ge::core::Vec3& to,
                                double radius);

}  // namespace shooters_edge::client
