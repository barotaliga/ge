// A BOT MAP BUILT FROM A MAP FILE, ITS THIRD STEP: THE WAYS (M83c phase 3). The areas
// (q3_botmap_areas.hpp) say where a bot can be; the ways say how it gets from one area into
// another, what that asks of it and what it costs. They are found by the bots' own movement
// numbers (`Q3AasPhysics`) and their own foresight (`q3_aas_predict`), so a built map asks of a
// bot only what the bots can do.
//
// - **Swimming**: between two liquid areas that share a face, through its middle.
// - **Ladders** (a version 38 map's): from a ladder area up into the area over it, down into a
//   ladder area under it, and off the top onto a floor beside it no lower than its bottom (from a
//   ladder area with a floor of its own, only a floor higher than a step); each ends 24 toward the
//   rungs so a climber faces them, and costs 10.
// - **On foot**: where a floor edge of one area and a floor edge of another stand in one upright
//   plane and overlap along it, the smallest rise between them (the longest overlap on a tie) says
//   the way: up to a step it is walked, up to a barrier it is jumped onto (never from or into a
//   ducked-only area), out of a liquid up to its depth a water jump, down a step walked, and lower
//   a walk off the ledge when the drop's column is clear and lands in that area.
// - **Jumps**: between floors apart, the closest points of their edges: a short level gap is
//   walked off, a fall with run speed enough walked off, otherwise jumped; never where there is a
//   floor within a barrier below either end, and only when the foresight of the run lands in the
//   other area (straight, or a unit to either side) without lava or slime.
// - **Off the edges**: from every floor edge, a drop 8 units beyond it to whatever area catches a
//   ducked box falling, when that is no way yet.
// - **What each costs**, in the routing's hundredths: walking 1, a barrier jump 100, a water jump
//   400, a ducked-only area entered from a standing one 300 more; a fall 70 plus 50 for each
//   gravity's worth of height, a jump 300 plus its run at 240 for each walk speed's worth; a fall
//   harder than the damage marks (5 and 10 health) 300 and 500 more, unless it lands in a liquid
//   or on a jump pad; a teleporter 50, a jump pad 250, one steered from straight up 300.
// - **Teleporters**: from each teleporter area of a trigger's box to where its destination lets a
//   body come down (moving at 400 the way the destination faces, foreseen until it lands).
// - **Jump pads**: from each jump pad area of a pusher's box to where its push (as the game aims
//   it at its target) throws a body, foreseen through any pad it lands on again; a pad that throws
//   nearly straight up also reaches every floor above it a body can steer onto at under 150.
// - **Never from a jump pad or a teleporter** into an ordinary area otherwise.
// - **Lifts, bobbing platforms and blast jumps** come from q3_botmap_movers.hpp, with the gear a
//   blast jump needs passed in (`q3_bot_blast_gear` gives Quake III Arena's own).
// - **Clusters** last: the areas cut at their doorways into the routing's clusters
//   (q3_botmap_clusters.hpp).
//
// The areas are taken in order and the candidates by a grid of their boxes in a fixed order, so
// the ways are the same on every machine.
//
// ge:summary A bot map's ways built from its areas: swim, walk, step, barrier jump,
// ge:summary water jump, ledges and jumps
// ge:keywords q3 bot-map aas-build botmap ways reachability walk-off-ledge barrier-jump water-jump
// ge:keywords jump travel-time q3_botmap_ways m83c ladder climb
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "brush/map.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_botmap_clusters.hpp"
#include "shooters_edge/q3/server/q3_botmap_movers.hpp"

namespace shooters_edge::server {

struct Q3BotWays {
  std::array<int32_t, kQ3TravelKinds> by_kind{};  // the ways made, by their Q3Travel
  int32_t ways = 0, way_areas = 0;                // all the ways; the areas with a way out
  int32_t pairs = 0, foresights = 0;              // area pairs looked at; jumps foreseen
  Q3BotClusters clusters;                         // the routing's clusters cut at doorways
};

// The ways between the areas of `aas` (built with no ways from `map`), stored in it, and every
// area put in a cluster (q3_botmap_clusters.hpp); `settings` give the bots' movement numbers,
// `gear` what a blast jump aims for and how hard the blast lifts (q3_botmap_movers.hpp).
void q3_botmap_ways(Q3Aas& aas, const ge::brush::Map& map, const Q3BotSettings& settings,
                    const Q3BotBlastGear& gear, Q3BotWays& out);
// Quake III Arena's own gear: its items' parts and its rocket's blast.
Q3BotBlastGear q3_bot_blast_gear();

}  // namespace shooters_edge::server
