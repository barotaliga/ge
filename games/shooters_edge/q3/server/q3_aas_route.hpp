// QUAKE III ARENA'S BOT ROUTES: how long a bot takes from an area of the bot map (q3_aas.hpp) to a
// goal area, and which way out of its area it takes first, as Quake III Arena's own bots time
// them, so their choices of goal and path come out as theirs did.
//
// - **Time**, in hundredths of a second: a way's own time, plus, inside each area crossed, the
//   straight run from where the bot came in to where it leaves, a third of the distance (walking
//   at 300), the whole distance in water, 1.3 times it where a bot can only crouch. A route that
//   starts at a bot's own place adds the run from there to its first way's start.
// - **What a bot may use** (`Q3Tfl` bits): the kinds of way (walk, jump, rocket jump ...) and the
//   kinds of area (air, water, slime, lava, do-not-enter, bridges, the teams' bars). A way or
//   area outside them is never taken. A way's own team bars are never read (as the original
//   bots), only an area's.
// - **Clusters and portals**: the bot map is cut into clusters joined by portal areas. Inside a
//   cluster the times to a goal are worked out by a label-correcting flood back from it; between
//   clusters, from the goal's portals out to every portal of the map, each portal crossed charged
//   its longest crossing. A start and goal in one cluster are routed inside it even when another
//   cluster would be shorter, as the original bots do. Every table worked out is kept, per goal
//   and per set of allowed kinds, until the areas a bot may enter change.
//
// ge:summary Quake III Arena's bot routes: travel times to a goal area and the first way to take
// ge:keywords q3 aas bot-routes travel-time routing-cache clusters portals travel-flags
// ge:keywords q3_aas_routes q3_aas_route q3_aas_area_time tfl-default botlib
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

#include "shooters_edge/q3/server/q3_aas.hpp"

namespace shooters_edge::server {

// What a bot may use on its way (bits).
namespace q3tfl {
inline constexpr int32_t kInvalid = 0x1, kWalk = 0x2, kCrouch = 0x4, kBarrierJump = 0x8,
                         kJump = 0x10, kLadder = 0x20, kWalkOffLedge = 0x80, kSwim = 0x100,
                         kWaterJump = 0x200, kTeleport = 0x400, kElevator = 0x800,
                         kRocketJump = 0x1000, kBfgJump = 0x2000, kGrapple = 0x4000,
                         kDoubleJump = 0x8000, kRampJump = 0x10000, kStrafeJump = 0x20000,
                         kJumpPad = 0x40000, kAir = 0x80000, kWater = 0x100000, kSlime = 0x200000,
                         kLava = 0x400000, kDoNotEnter = 0x800000, kFuncBob = 0x1000000,
                         kFlight = 0x2000000, kBridge = 0x4000000, kNotRed = 0x8000000,
                         kNotBlue = 0x10000000;
// What a bot uses unless it is told more (no rocket jumps, no grapple).
inline constexpr int32_t kDefault = kWalk | kCrouch | kBarrierJump | kJump | kLadder |
                                    kWalkOffLedge | kSwim | kWaterJump | kTeleport | kElevator |
                                    kAir | kWater | kJumpPad | kFuncBob;
}  // namespace q3tfl

// The bit a kind of way needs.
int32_t q3_tfl_of(Q3Travel kind);

// A table of times to one goal from every area of one cluster (or, for a portal table, from every
// portal), and the way each takes first (an index into the area's own ways).
struct Q3AasTable {
  std::vector<uint16_t> time;
  std::vector<int32_t> way;
};

struct Q3AasRoutes {
  const Q3Aas* aas = nullptr;
  std::vector<int32_t> area_tfl;  // per area: what entering it needs
  // Per area: the ways into it (from which area, which way), in the order the times below count.
  struct In {
    int32_t from = 0, way = 0;
  };
  std::vector<std::vector<In>> ins;
  // Per area, per way out of it, per way in: the run across the area between them.
  std::vector<std::vector<std::vector<uint16_t>>> across;
  std::vector<int32_t> portal_most;  // per portal: its longest crossing
  std::vector<bool> disabled;        // per area: shut to routing
  // The tables worked out: (cluster, goal area, allowed) and (goal area, allowed).
  std::map<std::tuple<int32_t, int32_t, int32_t>, Q3AasTable> area_tables;
  std::map<std::tuple<int32_t, int32_t>, Q3AasTable> portal_tables;
};

// The routes over `aas` (which must outlive them), nothing worked out yet.
Q3AasRoutes q3_aas_routes(const Q3Aas& aas);

// The time to run straight from `from` to `to` inside `area`.
uint16_t q3_aas_area_time(const Q3Aas& aas, int32_t area, sh::Vec3f from, sh::Vec3f to);

// The route from `area` (from `origin` in it when given) to `goal` using only what `allowed`
// lets a bot use: true with its time and the first way to take (an index into the bot map's
// ways; 0 when the bot is already in the goal area), false when the goal cannot be reached.
bool q3_aas_route(Q3AasRoutes& routes, int32_t area, const sh::Vec3f* origin, int32_t goal,
                  int32_t allowed, int32_t& time, int32_t& way);

// Shuts `area` to routing (`open` false) or opens it again; true when it was open before. The
// tables worked out are dropped when it changes.
bool q3_aas_open_area(Q3AasRoutes& routes, int32_t area, bool open);

}  // namespace shooters_edge::server
