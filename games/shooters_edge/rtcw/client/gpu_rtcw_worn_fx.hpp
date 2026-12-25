// QUAKE'S AND QUAKE II'S SHOTS THROWN AMONG THE WORLD'S EFFECTS: what rtcw_worn_fx.hpp told, by the
// functions those two games' own effects are thrown with.
//
//   row.effect = ... stage == FxStage::named && rtcw_worn_effect(h, s, t, out);
//
// ge:summary Worn weapons' puffs, blasts, blood, trails and rails by their own games' effects
// ge:keywords rtcw classic-remix cr_items worn-fx rtcw_worn_effect explosion-sprite blaster-specks
// ge:keywords model-fx te_railtrail
// ge:skill render classic
// ge:test tests/rtcw_worn_fx_test.cpp
#pragma once

#include "shooters_edge/client/world_fx.hpp"

namespace shooters_edge::client {

// False for an effect of another name.
bool rtcw_worn_effect(const FxHit& h, FxState& s, double t, FxFrame& out);

}  // namespace shooters_edge::client
