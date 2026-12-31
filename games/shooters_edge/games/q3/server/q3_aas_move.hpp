// QUAKE III ARENA'S BOT MOVES FORESEEN: the shared foresight (kits/gen3/aas_move.hpp) under the
// names the game's bots use. The calls are the kit's (`ge::gen3::aas_predict`,
// `ge::gen3::aas_physics_from` ...).
//
// ge:summary Quake III Arena's bot moves foreseen: the shared foresight under the game's names
// ge:keywords q3 aas bot-move predict-movement stop-events q3se bot-physics
// ge:skill bots shooter gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "gen3/aas_move.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_bot_settings.hpp"

namespace shooters_edge::server {

using Q3AasPhysics = ge::gen3::AasPhysics;
using Q3AasWorldHit = ge::gen3::AasWorldHit;
using Q3AasWorld = ge::gen3::AasWorld;
using Q3AasMoveAsk = ge::gen3::AasMoveAsk;
using Q3AasMove = ge::gen3::AasMove;
namespace q3se = ge::gen3::aas_stop;
inline constexpr int32_t kQ3AasWorldEntity = ge::gen3::kAasWorldEntity,
                         kQ3AasNoEntity = ge::gen3::kAasNoEntity;
static_assert(kQ3AasWorldEntity == ge::classic::kQ3EntityWorld &&
              kQ3AasNoEntity == ge::classic::kQ3EntityNone);

}  // namespace shooters_edge::server
