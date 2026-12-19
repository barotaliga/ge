// BOT DETOURS: spots off the shortest route between two areas of the bot map,
// so a team's bots heading for the enemy's base do not all run the same corridor (Team Arena's
// bots take one of them before the base when the game has a middle: the one flag, the middle
// obelisk).
//
// - **On the way**: a portal area (between clusters, or a view portal) that a bot reaches from
//   the start in at most 1.1 times the shortest route's time and that leaves at most 0.8 times
//   it to the goal.
// - **One spot a patch**: such areas touching each other are one patch; its spot is the area whose
//   centre is nearest the patch's middle, with its times out and on and the time the detour adds.
// - Patches are taken in area order, up to the number asked for.
//
// ge:summary Detour spots between two bot map areas, for routes other than the shortest
// ge:keywords aas detour alternative-route alt-route-goals portal-areas aas_detours
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "gen3/aas.hpp"

namespace ge::gen3 {

struct AasRoutes;

// A detour spot: its area and centre, the times to it from the start and on from it to the goal,
// and the time it adds to the shortest route (hundredths of a second).
struct Detour {
  int32_t area = 0;
  ge::shooter::Vec3f origin;
  int32_t out = 0, on = 0, added = 0;
};

// Up to `most` detour spots from `start` (in `start_area`) to `goal_area` by the ways `allowed`.
std::vector<Detour> aas_detours(AasRoutes& routes, ge::shooter::Vec3f start, int32_t start_area,
                                int32_t goal_area, int32_t allowed, size_t most);

}  // namespace ge::gen3
