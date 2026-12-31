// Quake II's figures' corpse marks (q2_corpse_marks.cpp), as the module's row gives them
// (ClientModule::corpse_marks).
//
// ge:summary Quake II's figures' corpse marks by model file: which fall when they die, their bones
// ge:keywords corpse-marks q2_corpse_marks ragdoll marks
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_mind.hpp"

namespace shooters_edge::client {

// The marks of `model` (its file as the game lists it), `kHumanMarks` for a player figure without
// its own; empty: it keeps the game's own death.
std::string_view q2_corpse_marks(std::string_view model);

// Their deaths that still act (ClientModule::dying_acts): the soldiers' that fires twice more, the
// trooper's with its gun running, the Makron's long stagger.
inline constexpr DyingAct kQ2DyingActs[] = {
    {"models/monsters/soldier/tris.md2", 272, ge::classic::q2_mind::kDyingShotDrops},
    {"models/monsters/soldierh/tris.md2", 272, ge::classic::q2_mind::kDyingShotDrops},
    {"models/monsters/infantry/tris.md2", ge::classic::q2_mind::kDyingBurstRun,
     ge::classic::q2_mind::kDyingBurstLast},
    {"models/monsters/boss3/rider/tris.md2", 251, ge::classic::q2_mind::kMakronTopples},
};

}  // namespace shooters_edge::client
