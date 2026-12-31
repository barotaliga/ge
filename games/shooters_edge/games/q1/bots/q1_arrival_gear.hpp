// QUAKE'S GEAR ON ARRIVAL (bots/arrival_gear.hpp's rule).
//
// QUAKE (`q1_take_map_gear`): run on the campaign host's map with the player in it; the pickups
// are touched by the program's own touch functions (so a mission pack's weapons and ammunition
// come in by its own rules), the ammunition fields scaled, and the next map entered by the
// program's own level change (SetChangeParms and the parms), as a real arrival is.
//
// ge:summary Quake's gear on arrival: the earlier maps' pickups taken, less the ammo monsters cost
// ge:keywords arrival-gear q1-arrival-gear q1_take_map_gear q1_gear_text kq1damage spawn-parms
// ge:keywords q1 mission-pack
// ge:skill shooter bots
// ge:test tests/shooters_edge_arrival_gear_test.cpp
#pragma once

#include <string>

#include "shooters_edge/bots/arrival_gear.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"

namespace shooters_edge::bots {

// Quake's four ammunition kinds' damage a unit (shells, nails, rockets, cells): a shell's pellets,
// a nail, a rocket's hit and blast, a cell's bolt.
inline constexpr double kQ1Damage[4] = {24, 9, 100, 30};
// Dissolution of Eternity's three more kinds (lava nails, multi rockets, plasma), after the four.
inline constexpr double kQ1PackDamage[3] = {15, 100, 60};

// QUAKE: on the campaign's map now, the player in `slot` takes every pickup the map placed (its
// program's touch, with him as `other`), then pays for the map's monsters (their health) and the
// margin out of each ammunition kind. Health is set full. Call it before the level change that
// carries the gear on.
GearLeg q1_take_map_gear(server::Campaign& c, int slot);
// The gear the player in `slot` holds now: his weapons by name, his ammunition, his armour.
std::string q1_gear_text(const server::Campaign& c, int slot);

}  // namespace shooters_edge::bots
