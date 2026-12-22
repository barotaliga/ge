// QUAKE III ARENA'S PREDICTION: our own player run ahead of the server by the kit's run ahead
// (gen3/run_ahead.hpp: the replay, the miss, the solids, the events) on this game's move
// (games/shooters_edge/q3/defs/q3_move.hpp), with what the body touches after each move.
//
// PICKUPS RUN AHEAD (`items`, the game's own switch): an item the run ahead touches and may take
// is taken at once: its pickup event raised on the player as the server raises it (so it is
// heard once and never again when the answer comes), the item left out of the drawn frame
// (`taken`) until the snapshots say, and a weapon put in hand with a round so it can be switched
// to. Each item once a frame; one's own team's flag is never run ahead.
//
// ge:summary Quake III Arena's own player predicted from the newest snapshot through unanswered
// ge:summary moves, misses smoothed, the move's events handed out once
// ge:keywords q3 prediction predict replay unanswered-moves miss smoothing correction events
// ge:keywords q3_predict_step cl_nopredict follow intermission command-time
// ge:keywords cg_predictitems item-pickup pickup-run-ahead taken
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gen3/run_ahead.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/q3/net/q3_net_client.hpp"
#include "shooters_edge/q3/net/q3_predict_solids.hpp"

namespace shooters_edge::net {

using Q3PredictedEvent = ge::gen3::RunEvent;

struct Q3Predict : ge::gen3::RunAhead<Q3AheadGame> {
  // What the move traces against: the level as the server has it, or with `solids` set theirs.
  ge::classic::Q3World world;
  bool items = true;          // pickups run ahead too (the game's own switch)
  int32_t game_type = 0;      // the server's game type, for whose flag may be taken
  int32_t fixed_msec = 0;     // the server's fixed step when it has one (its system info)
  bool no_footsteps = false;  // the server's setting
  // The clocks of another game's weapons in the slots (the server's `sv_wear`, its system info;
  // q3/server/q3_worn_arms.hpp), null: the game's own.
  const ge::classic::Q3WornClock* worn = nullptr;
  // Another game's armour, health and ammunition in the items' places, so a pickup runs ahead by
  // its rule (q3/defs/q3_worn_items.hpp); null: the game's own.
  const ge::classic::Q3WornItems* worn_items = nullptr;
  // Another game's physics under the body (the server's `sv_physics`, its system info): its
  // ground, air and water and its collision set (null: the game's own).
  ge::classic::Q3Feel feel{};
  const ge::shooter::CollisionSet* collision = nullptr;
  // Another game's boxes for the body (the server's `sv_body`, its system info), so the guess
  // stands, crouches and fits where the server's move does; null: the game's own.
  const ge::shooter::BodyBoxes* body = nullptr;
  std::vector<int32_t> taken;  // the item entities the last step's run ahead picked up
};

// One drawn frame, `dt` seconds after the last: `p.state` is the player to draw and `drawn` its
// origin with the correction still being smoothed away. False while there is no snapshot to
// draw at all.
bool q3_predict_step(Q3Predict& p, const Q3ClientEnd& end, double dt, ge::shooter::Vec3f& drawn);

}  // namespace shooters_edge::net
