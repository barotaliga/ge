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

#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"

namespace shooters_edge::client {

// False for an effect of another name.
bool rtcw_worn_effect(const FxHit& h, FxState& s, double t, FxFrame& out);

// The fire and the cases of a worn weapon, as its own game's module or the shared tables say.
LentFire rtcw_worn_lent_fire(const RtcwWornLook& look);
// The cases by the number a worn weapon's shot was told with (rtcw_shared_fx.hpp), or this game's.
const Ejection* rtcw_any_flash_case(int flash, bool monster);

}  // namespace shooters_edge::client
