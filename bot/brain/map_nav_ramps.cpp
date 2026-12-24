// The doors of a real map that turn down into a floor (map_nav_parts.hpp): a named
// `func_door_rotating` hinged along the floor that starts shut, a wall or a hatch, and once used
// lies as a plate or a ramp a player walks on (train's wall by the pools, the ramp out of fact1's
// pit). The nav's world holds each where it lies turned, so its floor gets nodes; the way through
// shuts them until it has turned.
//
// ge:summary The map nav's turned floors: doors that turn down into a ramp or a plate
// ge:keywords turned_floors turned_floor_nodes ramp drawbridge func_door_rotating hinge map-nav
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_q2_turned_floor_test.cpp
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/way_parts.hpp"

namespace ge::shooterbots::map_nav_parts {

namespace {

namespace sh = ge::shooter;

constexpr int kStartOpen = 1, kReverse = 2, kAlongX = 64, kAlongY = 128;  // a door's spawnflags
constexpr float kWide = 40;        // turned, at least this wide each way to be walked on, units
constexpr float kWalkable = 0.7f;  // a floor's normal rises this much or more
constexpr float kLevel = 0.98f;    // a floor this level is no ramp (a hatch at rest)
constexpr float kGrid = 16;        // the turned door's top looked at this often, units
constexpr int kFloorSpots = 6;     // and stood on in this many spots or more

float number_of(const EntityBlock& b, const char* key, float none) {
  const char* v = block_value(b, key);
  return v != nullptr ? static_cast<float>(std::atof(v)) : none;
}

// Where the box standing at `at` or up to `down` over it meets `lone`'s top as a floor.
bool stands_on(const sh::MoveWorld& lone, sh::Vec3f at, float down) {
  const sh::HullTrace tr = sh::player_trace(lone, at, {at.x, at.y, at.z - down});
  return !tr.startsolid && tr.fraction < 1 && tr.plane.normal.z >= kWalkable;
}

// The spots of `door`'s top a player stands on with room for him in the map around it, at most
// `kFloorSpots`; a floor rising more than `level` (its normal's) is not counted. None when it is
// too narrow to be walked on.
int floor_spots(const sh::MoveWorld& world, const sh::Solid& door, float level) {
  if (door.maxs.x - door.mins.x < kWide || door.maxs.y - door.mins.y < kWide) return 0;
  sh::MoveWorld lone;
  lone.solids[lone.count++] = door;
  int spots = 0;
  const sh::Vec3f lo = door.origin + door.mins, hi = door.origin + door.maxs;
  const float feet = -sh::kPlayerMins.z, tall = hi.z - lo.z + feet + 1;
  for (float x = lo.x + kGrid; x < hi.x && spots < kFloorSpots; x += kGrid)
    for (float y = lo.y + kGrid; y < hi.y && spots < kFloorSpots; y += kGrid) {
      const sh::Vec3f over{x, y, hi.z + feet + 1};
      const sh::HullTrace tr = sh::player_trace(lone, over, {x, y, over.z - tall});
      if (tr.fraction < 1 && tr.plane.normal.z >= kWalkable && tr.plane.normal.z <= level &&
          sh::box_free(world, tr.endpos))
        spots++;
    }
  return spots;
}

}  // namespace

void turned_floors(const BotView& s, const sh::MapSpec& spec, ge::brush::BrushTracer* tracer,
                   const std::vector<EntityBlock>& blocks, sh::MoveWorld& world,
                   std::vector<NavBridge>& bridges, std::vector<int32_t>& rest_ramps) {
  rest_ramps.clear();
  if (tracer == nullptr || !spec.brushes) return;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    const int flags = static_cast<int>(number_of(b, "spawnflags", 0));
    if (cn == nullptr || model == nullptr || model[0] != '*' ||
        std::strcmp(cn, "func_door_rotating") != 0 || (flags & kStartOpen) != 0 ||
        (flags & (kAlongX | kAlongY)) == 0 || block_value(b, "targetname") == nullptr ||
        world.count >= sh::kMaxSolids)
      continue;
    const int m = std::atoi(model + 1), e = way_parts::edict_of(s, model);
    const ModelBox box = model_box(spec, m);
    if (e < 0 || m <= 0 || !box.ok) continue;
    float turn = number_of(b, "distance", 0);
    if (turn == 0) turn = 90;
    if ((flags & kReverse) != 0) turn = -turn;
    const sh::Vec3f open = (flags & kAlongX) != 0 ? sh::Vec3f{0, 0, turn} : sh::Vec3f{turn, 0, 0};
    const sh::Edict& de = s.sv.edicts[static_cast<size_t>(e)];
    const auto lying = [&](const sh::Vec3f& angles) {
      return sh::turned_brushes_solid(*tracer, static_cast<uint32_t>(m), de.origin, box.mins,
                                      box.maxs, angles);
    };
    // One that rests as a ramp is walked on where it rests, and swings up off its way only while it
    // is used (train's ramp out of the hall by the pools, a button under it). Not one that swings
    // for good and lies as a ramp there too: that is where it is once he has been by (power2's,
    // down to the data disc as its guard dies: he took the disc and knew no way back up).
    const sh::Solid rests = lying({0, 0, 0});
    const sh::Solid turned = lying(open);
    const bool lies = floor_spots(world, turned, 1) >= kFloorSpots;
    const bool for_good = number_of(b, "wait", 3) < 0;
    if (!(for_good && lies) && floor_spots(world, rests, kLevel) >= kFloorSpots) {
      world.solids[world.count++] = rests;
      rest_ramps.push_back(e);
      continue;
    }
    if (!lies) continue;
    NavBridge br;
    br.ent = e;
    br.spawn = de.origin;
    br.turns = br.ramp = true;
    br.spawn_angles = {};  // shut as the map drew it, however it lies on a map come back to
    br.solid = world.count;
    world.solids[world.count++] = turned;
    bridges.push_back(br);
  }
}

bool stands_over(const sh::MoveWorld& world, sh::Vec3f at, float top) {
  constexpr float kOver = 4,
                  kUnder = 4;  // units: higher than the bridge, and resting on that floor
  if (at.z + sh::kPlayerMins.z < top + kOver) return false;
  sh::MoveWorld lone;
  lone.solids[lone.count++] = world.solids[0];
  return stands_on(lone, at, kUnder);
}

void turned_floor_nodes(const sh::MoveWorld& world, const NavGraph& g, NavBridge& br) {
  constexpr float kUnder = 20;  // the turned floor at most this far under a node's feet, units
  if (br.solid < 0) return;
  sh::MoveWorld lone;
  lone.solids[lone.count++] = world.solids[br.solid];
  for (size_t n = 0; n < g.nodes.size(); n++)
    if (!g.nodes[n].swim && stands_on(lone, g.nodes[n].origin, kUnder))
      br.nodes.push_back(static_cast<int32_t>(n));
}

}  // namespace ge::shooterbots::map_nav_parts
