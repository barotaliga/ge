// QUAKE II'S GEAR ON ARRIVAL (bots/arrival_gear.hpp's rule): each earlier map started on a scratch
// server, its item rows taken into a body by `sq_pick_up`, its monsters paid for out of each
// ammunition kind by its damage a unit; the body is then the player's on the map he arrives on.
// And the campaign's order a playthrough enters its maps, read off the maps' level changes.
//
// ge:summary Quake II's gear on arrival and its campaign's map order
// ge:keywords arrival-gear q2_arrival_body q2_gear_text q2_campaign_order kq2damage q2
// ge:skill shooter bots
// ge:test tests/shooters_edge_arrival_gear_test.cpp
#pragma once

#include <string>
#include <vector>

#include "shooters_edge/bots/arrival_gear.hpp"
#include "shooters_edge/games/q2/defs/q2_pack.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::bots {

namespace gc = ge::classic;

// Quake II's by `SqAmmo` (0 for a kind that is no shot: none, traps, teslas).
inline constexpr double kQ2Damage[server::kSqAmmoKinds] = {0,  48, 8,  120, 100, 20, 125,
                                                           90, 0,  10, 90,  0,   45};

// QUAKE II: the body a player arrives on the map after `before` with (the new game's body, then
// each earlier map's pickups taken and its monsters paid for, at `skill` with `pack`'s rules),
// one leg each in `legs`. False with `error` when a map does not load.
bool q2_arrival_body(server::MapLoader load, void* ctx, gc::Q2Pack pack, int skill,
                     const std::vector<std::string>& before, server::SqBody& out,
                     std::vector<GearLeg>& legs, std::string& error);
// The body's gear: its weapons by name, its ammunition, its armour.
std::string q2_gear_text(const server::SqBody& body, gc::Q2Pack pack);

// QUAKE II's campaign in the order a playthrough first enters its maps, read off the maps
// themselves: from `first`, each map's level changes followed within its unit (breadth first) and
// a change to a new unit (`*`) taken once the unit is done. Maps the loader lacks are left out.
std::vector<std::string> q2_campaign_order(server::MapLoader load, void* ctx,
                                           const std::string& first);

// One of `from`'s level changes that leads to `to`: the start it names there ("" the map's own)
// and where the change stands in `from`.
struct Q2ComingIn {
  std::string place;
  ge::shooter::Vec3f at{};
};
std::vector<Q2ComingIn> q2_coming_in(server::MapLoader load, void* ctx, const std::string& from,
                                     const std::string& to);

}  // namespace shooters_edge::bots
