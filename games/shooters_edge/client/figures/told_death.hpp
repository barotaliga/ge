// A DEATH TOLD (a film's: docs/movies.md): how someone died, thrown which way and how long ago, for
// the body to be drawn as it is that long after. The body is worked out from this alone
// (fallen.hpp's `lay_told`), so it lies the same however the moment is come to.
//
// ge:summary A death as a film tells it: limp or in pieces, its push and speed, how long ago
// ge:keywords told-death film movie dies limp gibbed push force ragdoll
// ge:skill shooter movie
// ge:test tests/shooters_edge_told_deaths_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

inline constexpr int32_t kFallenPlaces = 24;  // the dead that lie as bodies at once

struct ToldDeath {
  double since_s = -1;  // how long dead; below 0: not told dead
  bool gibbed = false;
  bool body = true;           // a body of its own falls or tears; else its game's own pieces fly
  ge::shooter::Vec3f push{};  // what the blow gave it, the map's units a second
  ge::shooter::Vec3f velocity{};  // that, and its own way before
  double pose_s = 0;              // how far into its legs' clip it was
  uint32_t seed = 1;              // which death this is: another for another one
  bool told() const { return since_s >= 0; }
};

}  // namespace shooters_edge::client
