// WHAT STANDS IN THE WAY OF A PLAYER RUN AHEAD of a Quake III Arena server (q3_predict.hpp): the
// level's brushes and, off the newest snapshot, every entity the server marked as solid for a
// client that runs its own moves: a door, a lift or any other brush model where its path has
// it at the snapshot's time, turned as it is, and another player or thing as the box its state
// packs (half a width, a depth below the origin, a height above it). The player itself is left
// out. Without them the run ahead walks through a shut door and another player, and the
// server's answer is a miss every frame they are leant on.
//
// A LIFT CARRIES. The solids stand where the snapshot has them, as the player it shows does. A
// player run ahead who stands on a brush model is carried by as far as the model's path goes
// on to the time of the move (`q3_solid_carries`), the way the server lifts him with it.
//
// The traces are the server's own (q3/server/q3_space.hpp's seam over the brush tracer): the
// map first, then each solid, the nearest hit kept, a start inside one kept whatever follows.
//
// ge:summary The doors, lifts and other players a Quake III Arena client's own moves collide with
// ge:keywords q3 prediction solids door lift mover other-players packed-box brush-model
// ge:keywords q3_solids_from q3_solid_world
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_solids_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"
#include "shooters_edge/q3/server/q3_space.hpp"

namespace shooters_edge::net {

struct Q3Solid {
  int32_t number = 0;    // the entity
  bool brushes = false;  // a brush model of the map (`model`), else a box
  int32_t model = 0;
  ge::shooter::Vec3f origin, angles;    // where it stands at the snapshot's time
  ge::shooter::Vec3f mins, maxs;        // a box's, about its origin
  ge::classic::Q3Trajectory path = {};  // a brush model's, to say where it goes on to
};

// The level and what stands in it. `map` must be set (q3_brush_collide over the level's tracer)
// before `world()` is asked; the answer points at this, which must stay where it is.
struct Q3SolidWorld {
  server::Q3Collide map;
  std::vector<Q3Solid> solids;
  ge::classic::Q3World world();
};

// How far the brush model `number` goes on from where the snapshot has it by `at_ms` (a lift's
// rise under a player who stands on it); nothing for a box or an entity not held.
ge::shooter::Vec3f q3_solid_carries(const Q3SolidWorld& world, int32_t number, int32_t at_ms);
// Whether `number` is a brush model on its way somewhere.
bool q3_solid_moves(const Q3SolidWorld& world, int32_t number);

// `out` as `snap` has it, the entity `self` left out. The number kept.
int q3_solids_from(const Q3ServerStream& stream, const Q3Snapshot& snap, int32_t self,
                   std::vector<Q3Solid>& out);

}  // namespace shooters_edge::net
