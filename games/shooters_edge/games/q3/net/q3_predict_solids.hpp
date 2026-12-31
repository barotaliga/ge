// WHAT STANDS IN THE WAY OF A PLAYER RUN AHEAD of a Quake III Arena server: the kit's solids off a
// snapshot (gen3/run_ahead.hpp) with this game's entity paths and trace, and the level and them
// as the world its move traces against (`Q3SolidWorld::world`).
//
// ge:summary The doors, lifts and other players a Quake III Arena client's own moves collide with
// ge:keywords q3 prediction solids door lift mover other-players packed-box brush-model
// ge:keywords q3_solids_from q3_solid_world
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_solids_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gen3/run_ahead.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"

namespace shooters_edge::net {

struct Q3Predict;

// What the game hands the kit's run ahead (`move`: q3_predict.cpp).
struct Q3AheadGame {
  using PlayerState = ge::classic::Q3PlayerState;
  using Beside = ge::gen3::NoBeside;
  using Trace = ge::classic::Q3Trace;
  static constexpr int32_t kEntityNone = ge::classic::kQ3EntityNone;
  static constexpr int32_t kEntityWorld = ge::classic::kQ3EntityWorld;
  static constexpr int32_t kSolidBrushModel = server::kQ3SolidBrushModel;
  static constexpr int32_t kPutMark = ge::classic::kQ3EfTeleportBit;
  static ge::gen3::Path place_path(const Q3EntityState& e) { return ge::classic::q3_path(e.pos); }
  static ge::gen3::Path turn_path(const Q3EntityState& e) { return ge::classic::q3_path(e.apos); }
  static bool ready(const Q3Predict& p);
  static PlayerState player_of(const Q3ServerStream& stream) { return q3_player_of(stream); }
  static bool runs_on(const PlayerState& ps);
  static void move(Q3Predict& p, const Q3ClientEnd& end, const Q3Snapshot& snap, PlayerState& ps,
                   Beside& beside, const Q3Command& cmd);
  static bool takes(const Q3Predict& p, const Q3EntityState& e, const PlayerState& ps,
                    int32_t at_ms);
  static void took(Q3Predict& p, const Q3EntityState& e, PlayerState& ps);
};

using Q3Solid = ge::gen3::RunSolid;

// The level and what stands in it. `map` must be set (q3_brush_collide over the level's tracer)
// before `world()` is asked; the answer points at this, which must stay where it is.
struct Q3SolidWorld : ge::gen3::SolidWorld<Q3AheadGame> {
  ge::classic::Q3World world();
};

inline ge::shooter::Vec3f q3_solid_carries(const Q3SolidWorld& world, int32_t number,
                                           int32_t at_ms) {
  return ge::gen3::solid_carries(world, number, at_ms);
}
inline bool q3_solid_moves(const Q3SolidWorld& world, int32_t number) {
  return ge::gen3::solid_moves(world, number);
}
inline int q3_solids_from(const Q3ServerStream& stream, const Q3Snapshot& snap, int32_t self,
                          std::vector<Q3Solid>& out) {
  return ge::gen3::solids_from<Q3AheadGame>(stream, snap, self, out);
}

}  // namespace shooters_edge::net
