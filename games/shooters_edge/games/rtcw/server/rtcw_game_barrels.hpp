// Return to Castle Wolfenstein's barrels in single player, and the fire that flies from them.
//
// A barrel struck first leaks (one of oil: a slick a player slips on), then bursts: what it names
// is used, its lid flies off ahead and up and kills what it meets, and a moment later the blast
// comes. One marked so smokes on for a while. It crumples, driven back by the blow, and lies there
// for half a minute.
//
// A jet of flame a map lets fly (`props_FireColumn`) is the same thing in the air as a lid, drawn
// as fire: along a line or falling, straight or in a spiral, toward what it names.
//
// ge:summary Return to Castle Wolfenstein's bursting barrels: slick, blast, lid, smoke, fire column
// ge:keywords rtcw props_flamebarrel props_firecolumn oil-slick lid blast smoke corkscrew
// ge:skill shooter
// ge:test tests/rtcw_game_furniture_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwFurniture;

// Single player's types of what flies from one, and the events of a barrel.
inline constexpr int32_t kRtcwTypeLid = 24, kRtcwTypeFireColumn = 27, kRtcwTypeSmokeColumn = 28;
inline constexpr int32_t kRtcwSpEventSmallBurst = 107, kRtcwSpEventSlick = 118,
                         kRtcwSpEventSlickGone = 119, kRtcwSpEventLidBounce = 121;

// It was struck and still stands.
void rtcw_barrel_leaks(RtcwGameRules& r, RtcwFurniture& f);
// Struck for the last time, `f.dealt` by `f.dealt_by`.
void rtcw_barrel_bursts(RtcwGameRules& r, RtcwFurniture& f);
// Its slick under the player's feet.
void rtcw_barrel_slips(RtcwGameRules& r, const RtcwFurniture& f);
// One frame of what comes after a burst; and one step of its crumpling.
void rtcw_barrel_goes_on(RtcwGameRules& r, RtcwFurniture& f);
void rtcw_barrel_driven(RtcwGameRules& r, const RtcwFurniture& f);
// The map's jets of flame that were used, let fly.
void rtcw_fire_columns_frame(RtcwGameRules& r);
// What a barrel flings about: its lid, and itself.
const ge::classic::RtcwCharge& rtcw_flung_charge();

}  // namespace shooters_edge::server
