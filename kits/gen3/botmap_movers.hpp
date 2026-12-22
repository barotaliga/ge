// A BOT MAP'S WAYS THAT RIDE OR BLAST: the ways of a built bot map (botmap_ways.hpp) that a
// moving platform carries or a weapon's blast throws, found from the map's entities.
//
// - **Lifts** (`func_plat`): its top where the map places it, its foot `height` lower (the model's
//   height less its `lip`, 8, when it names none). From an area beside the foot (8 spots round
//   it: the sides' middles and the corners) to the nearest ground area beside the head in rings
//   4, 8 and 12 units further out, when a ducked body can step there from the platform's middle.
//   It costs 50 and the ride's time at its `speed` (200 when it names none).
// - **Bobbing platforms** (`func_bobbing`): `height` (32) each way along its axis (x, y by its
//   flags, else up and down). Its top at each end is a rectangle a body stands on; every area
//   whose floor's edge comes within 192 of it (a level gap a body clears, not more than 32 up,
//   not more than 128 down, and onto an overlap or downwards) boards there, and every one it
//   reaches the same way at the other end leaves there. Up and down platforms carry up only;
//   level ones both ways. Each costs 300.
// - **Trains** (`func_train`) of Quake's and Quake II's maps that shuttle between two path corners
//   along one axis: ridden as a bobbing platform along that axis (the game sets a train's model
//   with its lowest corner on each path corner). A train whose round has more stops, none where
//   it waits for a trigger, is ridden leg by leg: each leg along one axis carries from its start
//   to its end only (`kBotTrainLeg`); a leg into a Quake II stop that jumps the train is none.
// - **Blast jumps**: from every ordinary grounded area to an area worth one (an item whose part
//   is a heavy weapon, a big armour or health, or a power, and every jump pad area), onto its
//   floor at least 64 higher, when the blast's lift and a run under 300 land the body there
//   without lava or slime (foreseen). Each costs 500. A goal area keeps `kAasBlastGoal`.
//
// ge:summary A built bot map's lifts, bobbing platforms and blast jumps, from the map's entities
// ge:keywords bot-map aas-build botmap movers elevator func-plat func-bobbing rocket-jump
// ge:keywords weapon-jump blast-jump botmap_movers m83c func-train path-corner
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "brush/compile/tree.hpp"
#include "brush/map.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_move.hpp"

namespace ge::gen3 {

// What a blast jump asks of the game: whether a map entity's item is worth one (the game reads its
// own items: by their parts, the heavy weapons, the big armour and health, the powers) and the
// blast's reach, which is also its lift (no `worth` or no reach: no blast jumps).
struct BlastGear {
  const void* ctx = nullptr;
  bool (*worth)(const void* ctx, std::string_view classname, int32_t spawnflags) = nullptr;
  float blast = 0;
};

// One way found: from area `from`.
struct BotWayMade {
  int32_t from = 0;
  AasWay way;
};

// What the finders read: the bot map, the bots' numbers, a world that answers liquids (the
// foresight's) and one that answers solids (a blast's line, an item's drop), the ways already
// made (per area; a pair already joined gets no other), and the farthest jump.
struct BotMoverAsk {
  const Aas& aas;
  const AasPhysics& ph;
  const AasWorld& liquids;
  const AasWorld& solids;
  const std::vector<std::vector<AasWay>>& made;
  float far = 0;
};

// A point written as three numbers ("x y z"); missing ones are 0.
sh::Vec3f botmap_point(const std::string& text);

void botmap_lifts(const BotMoverAsk& ask, const ge::brush::Map& map, std::vector<BotWayMade>& out);
void botmap_bobbing(const BotMoverAsk& ask, const ge::brush::Map& map,
                    std::vector<BotWayMade>& out);
void botmap_trains(const BotMoverAsk& ask, const ge::brush::Map& map, std::vector<BotWayMade>& out);
// Marks the goal areas in `aas` (`kAasBlastGoal`); returns the foresights run, -1 when `onward`
// gave it up.
int32_t botmap_blast_jumps(const BotMoverAsk& ask, Aas& aas, const ge::brush::Map& map,
                           const BlastGear& gear, std::vector<BotWayMade>& out,
                           const ge::brush::mapc::Onward& onward = {});

}  // namespace ge::gen3
