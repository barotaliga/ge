// WHAT IS THROWN AND LAUNCHED IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein.
//
// - Both grenades fly alike, at 900 a second when aimed highest; dynamite drops short, and lies
//   where it lands until someone arms it. Nobody does: it sinks away after fifteen seconds.
// - A blast reaches as far, in units, as it does harm in the middle, and shakes the view of
//   everyone within four times that.
// - The panzerfaust's rocket goes straight where the eyes look, from beside them, and its tube
//   empties the player's charge.
// - A live grenade in the hand of one who dies slips out and goes on burning.
//
// In flight they are rtcw_game_missiles.hpp's.
//
// ge:summary Return to Castle Wolfenstein's multiplayer grenades, dynamite and rockets launched
// ge:keywords rtcw match grenade pineapple dynamite panzerfaust throw rocket shake charge-bar
// ge:keywords rtcw_match_launch rtcw_match_shake
// ge:skill shooter
// ge:test tests/rtcw_match_missiles_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What `charge` flies as, thrown by `slot` looking along `view` now.
RtcwFlight rtcw_match_throw(const RtcwGameRules& r, int32_t slot,
                            const ge::classic::RtcwCharge& charge, ge::shooter::Vec3f view);
// The player's weapon thrown or launched; false for one that is neither.
bool rtcw_match_launch(RtcwGameRules& r, int32_t slot);
// The live grenade in the hand of `slot` slips out of it as it dies, its fuse still burning.
void rtcw_match_drop_live(RtcwGameRules& r, int32_t slot);
// Everyone with a body within `reach` of `at` has their view shaken, the nearer the harder.
void rtcw_match_shake(RtcwGameRules& r, sh::Vec3f at, float reach);

}  // namespace shooters_edge::server
