// The doors of a real map that turn down into a floor (map_nav_parts.hpp): a named
// `func_door_rotating` hinged along the floor that starts shut, a wall or a hatch, and once used
// lies as a plate or a ramp a player walks on (train's wall by the pools, the ramp out of fact1's
// pit). The nav's world holds each where it lies turned, so its floor gets nodes; the way through
// shuts them until it has turned. And the trapdoor that falls from under whoever steps on it
// (city1's, two leaves over lava, 0.1 s after the trigger at its mouth): what is left to walk on is
// the edge of the leaf hanging from its hinge, a lip along the wall, and the world holds that. And
// a ramp's second way, over it while a button holds it swung up (`swung_spans`). And the walls put
// up as a floor over a gap (`walls_put_up`).
//
// ge:summary The map nav's turned floors: doors that turn down into a ramp or a plate
// ge:keywords turned_floors turned_floor_nodes ramp drawbridge func_door_rotating hinge
// ge:keywords swung_spans raised-ramp six-seconds shot-button
// ge:keywords map-nav trapdoor trap-lip hanging-leaf walls_put_up func_wall appears lab bridge
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_q2_turned_floor_test.cpp
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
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
constexpr float kTrapOver = 24;    // a trap's trigger starts at most this far over its floor, units
constexpr float kLipDown = 8;      // a hanging leaf's top this near its floor's height is a lip
constexpr float kLipWide = 16;     // and this wide at least
constexpr float kWallFloor = 64;   // a wall put up is a floor this wide each way or more, units
constexpr float kWallThick = 96;   // at most this thick
constexpr float kWallOver = 64;    // and with this much room under it: over a gap, units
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

// Whether a trigger lies over the floor `rests` and sets it falling by its name: a trap.
bool trap_sprung(const sh::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                 const sh::Solid& rests, const char* name) {
  const sh::Vec3f lo = rests.origin + rests.mins, hi = rests.origin + rests.maxs;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* target = block_value(b, "target");
    const char* model = block_value(b, "model");
    if (cn == nullptr || target == nullptr || model == nullptr || model[0] != '*' ||
        std::strncmp(cn, "trigger_", 8) != 0 || std::strcmp(target, name) != 0)
      continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    if (box.ok && box.mins.x < hi.x && box.maxs.x > lo.x && box.mins.y < hi.y &&
        box.maxs.y > lo.y && box.mins.z < hi.z + kTrapOver && box.maxs.z > hi.z)
      return true;
  }
  return false;
}

// Whether the leaf hanging open leaves a lip as high as the floor it was, wide enough for a foot.
bool leaves_lip(const sh::Solid& rests, const sh::Solid& hangs) {
  const float down = (rests.origin.z + rests.maxs.z) - (hangs.origin.z + hangs.maxs.z);
  return down < kLipDown && down > -kLipDown && hangs.maxs.x - hangs.mins.x >= kLipWide &&
         hangs.maxs.y - hangs.mins.y >= kLipWide;
}

}  // namespace

void turned_floors(const BotView& s, const sh::MapSpec& spec, ge::brush::BrushTracer* tracer,
                   const std::vector<EntityBlock>& blocks, sh::MoveWorld& world,
                   std::vector<NavBridge>& bridges, std::vector<int32_t>& rest_ramps,
                   std::vector<int32_t>& trap_lips) {
  rest_ramps.clear();
  trap_lips.clear();
  if (tracer == nullptr || !spec.brushes) return;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    const int flags = static_cast<int>(number_of(b, "spawnflags", 0));
    if (cn == nullptr || model == nullptr || model[0] != '*' ||
        std::strcmp(cn, "func_door_rotating") != 0 || (flags & (kAlongX | kAlongY)) == 0 ||
        block_value(b, "targetname") == nullptr || world.count >= sh::kMaxSolids)
      continue;
    const int m = std::atoi(model + 1), e = way_parts::edict_of(s, model);
    const ModelBox box = model_box(spec, m);
    if (e < 0 || m <= 0 || !box.ok) continue;
    if (std::any_of(bridges.begin(), bridges.end(),
                    [&](const NavBridge& br) { return br.ent == e; }))
      continue;  // a flat plate that starts turned up: a bridge already
    float turn = number_of(b, "distance", 0);
    if (turn == 0) turn = 90;
    if ((flags & kReverse) != 0) turn = -turn;
    const sh::Vec3f open = (flags & kAlongX) != 0 ? sh::Vec3f{0, 0, turn} : sh::Vec3f{turn, 0, 0};
    const sh::Edict& de = s.sv.edicts[static_cast<size_t>(e)];
    const auto lying = [&](const sh::Vec3f& angles) {
      return sh::turned_brushes_solid(*tracer, static_cast<uint32_t>(m), de.origin, box.mins,
                                      box.maxs, angles);
    };
    // One that starts turned up and lies as the map drew it once it is used, no plate for the
    // weight under its hinge (fact1's drawbridge over the lava, down for three seconds).
    if ((flags & kStartOpen) != 0) {
      const sh::Solid down = lying({0, 0, 0});
      if (floor_spots(world, down, 1) < kFloorSpots) continue;
      NavBridge br;
      br.ent = e;
      br.spawn = de.origin;
      br.turns = br.ramp = br.lies = true;
      br.spawn_angles = sh::length(de.angles) < 1 ? kTurnedDown : de.angles;
      br.solid = world.count;
      world.solids[world.count++] = down;
      bridges.push_back(br);
      continue;
    }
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
    if (floor_spots(world, rests, 1) >= kFloorSpots && leaves_lip(rests, turned) &&
        trap_sprung(spec, blocks, rests, block_value(b, "targetname"))) {
      world.solids[world.count++] = turned;
      trap_lips.push_back(e);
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

void walls_put_up(const BotView& s, const sh::MapSpec& spec, ge::brush::BrushTracer* tracer,
                  const std::vector<EntityBlock>& blocks, sh::MoveWorld& world,
                  std::vector<NavBridge>& bridges) {
  constexpr int kAppears = 1, kToggle = 2, kStartOn = 4;
  if (tracer == nullptr || !spec.brushes) return;
  int unseen = static_cast<int>(s.sv.edicts.size());  // slots no entity has, from the last
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    const int flags = static_cast<int>(number_of(b, "spawnflags", 0));
    if (cn == nullptr || model == nullptr || model[0] != '*' || std::strcmp(cn, "func_wall") != 0 ||
        (flags & (kAppears | kToggle)) == 0 || (flags & kStartOn) != 0 ||
        block_value(b, "targetname") == nullptr || world.count >= sh::kMaxSolids)
      continue;
    const int m = std::atoi(model + 1);
    const ModelBox box = model_box(spec, m);
    if (m <= 0 || !box.ok) continue;
    const sh::Vec3f d = box.maxs - box.mins;
    if (d.x < kWallFloor || d.y < kWallFloor || d.z > kWallThick) continue;
    const sh::Solid drawn =
        sh::brushes_solid(*tracer, static_cast<uint32_t>(m), {}, box.mins, box.maxs);
    if (floor_spots(world, drawn, 1) < kFloorSpots) continue;
    // One that stands on the map's floor (a crate, a wall across a way) is no bridge.
    const sh::Vec3f under{(box.mins.x + box.maxs.x) / 2, (box.mins.y + box.maxs.y) / 2,
                          box.mins.z - sh::kPlayerMaxs.z - 1};
    const sh::HullTrace room =
        sh::player_trace(world, under, {under.x, under.y, under.z - kWallOver});
    if (room.startsolid || room.fraction < 1) continue;
    NavBridge br;
    br.ent = way_parts::edict_of(s, model);  // up already, on a map come back to
    if (br.ent < 0) br.ent = --unseen;
    if (unseen < s.sv.num_edicts) break;  // no slot left that no entity has
    br.lit = true;
    br.wall = m;
    br.solid = world.count;
    world.solids[world.count++] = drawn;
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

std::vector<MapNav::Hatch> swung_spans(const BotView& s, const sh::MapSpec& spec,
                                       ge::brush::BrushTracer* tracer,
                                       const std::vector<EntityBlock>& blocks,
                                       const sh::MoveWorld& world,
                                       const std::vector<int32_t>& ramps, const NavGraph& g,
                                       std::vector<NavExtraLink>& links) {
  constexpr float kFoot = 64;    // a way over starts at most this far back from the hinge, units
  constexpr float kOnto = 24;    // or this far out on it
  constexpr float kPast = 72;    // and ends at most this far past its free end
  constexpr float kStepUp = 18;  // the move steps up this far
  constexpr float kOff = 48;     // and he steps down off its end this far
  constexpr float kPace = 16;    // proven a pace of this at a time
  constexpr float kRun = 300;    // walked at this speed, units/s
  std::vector<MapNav::Hatch> out;
  if (tracer == nullptr || ramps.empty()) return out;
  const auto swung = std::make_unique<sh::MoveWorld>(world);
  for (const EntityBlock& b : blocks) {
    const char* model = block_value(b, "model");
    if (model == nullptr || model[0] != '*') continue;
    const int m = std::atoi(model + 1), e = way_parts::edict_of(s, model);
    if (e < 0 || std::find(ramps.begin(), ramps.end(), e) == ramps.end()) continue;
    const int flags = static_cast<int>(number_of(b, "spawnflags", 0));
    float turn = number_of(b, "distance", 0);
    if (turn == 0) turn = 90;
    if ((flags & kReverse) != 0) turn = -turn;
    const sh::Vec3f open = (flags & kAlongX) != 0 ? sh::Vec3f{0, 0, turn} : sh::Vec3f{turn, 0, 0};
    const ModelBox box = model_box(spec, m);
    const sh::Vec3f hinge = s.sv.edicts[static_cast<size_t>(e)].origin;
    const auto lying = [&](const sh::Vec3f& angles) {
      return sh::turned_brushes_solid(*tracer, static_cast<uint32_t>(m), hinge, box.mins, box.maxs,
                                      angles);
    };
    const sh::Solid rests = lying({0, 0, 0}), up = lying(open);
    int32_t at = -1;
    for (int32_t k = 0; k < world.count && at < 0; k++) {
      const sh::Solid& so = world.solids[k];
      if (length(so.origin - rests.origin) + length(so.mins - rests.mins) +
              length(so.maxs - rests.maxs) <
          0.1f)
        at = k;
    }
    if (at < 0) continue;
    swung->solids[at] = up;
    // Out from the hinge along the way it reaches furthest.
    const sh::Vec3f mid = (up.mins + up.maxs) * 0.5f;
    const bool on_x = std::fabs(mid.x) > std::fabs(mid.y);
    const float way = (on_x ? mid.x : mid.y) > 0 ? 1.f : -1.f;
    const float reach =
        on_x ? (way > 0 ? up.maxs.x : -up.mins.x) : (way > 0 ? up.maxs.y : -up.mins.y);
    const float half = (on_x ? up.maxs.y - up.mins.y : up.maxs.x - up.mins.x) * 0.5f;
    const auto along = [&](const sh::Vec3f& o) {
      return (on_x ? o.x - hinge.x : o.y - hinge.y) * way;
    };
    const auto aside = [&](const sh::Vec3f& o) {
      return std::fabs(on_x ? o.y - hinge.y - mid.y : o.x - hinge.x - mid.x);
    };
    const auto walks = [&](sh::Vec3f from, const sh::Vec3f& to) {
      sh::Vec3f d{to.x - from.x, to.y - from.y, 0};
      const float far = length(d);
      d = d * (kPace / far);
      for (float gone = 0; gone + kPace < far; gone += kPace) {
        const sh::Vec3f high{from.x, from.y, from.z + kStepUp};
        const sh::HullTrace over = sh::player_trace(*swung, high, high + d);
        if (over.startsolid || over.fraction < 1) return false;
        const sh::HullTrace down = sh::player_trace(
            *swung, over.endpos, {over.endpos.x, over.endpos.y, over.endpos.z - kStepUp - kOff});
        // Steep only where he comes down off its end, along the end's own face.
        const bool off = along(down.endpos) > reach - kOnto;
        if (down.fraction >= 1 || (down.plane.normal.z < kWalkable && !off)) return false;
        from = down.endpos;
      }
      return std::fabs(from.z - to.z) <= kStepUp;
    };
    std::vector<int32_t> feet, ends;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f& o = g.nodes[n].origin;
      if (g.nodes[n].swim || g.nodes[n].mover >= 0 || aside(o) > half) continue;
      const float a = along(o);
      if (a >= -kFoot && a <= kOnto && std::fabs(o.z - 24 - hinge.z) <= 2 * kStepUp)
        feet.push_back(static_cast<int32_t>(n));
      if (a >= reach - kOnto && a <= reach + kPast &&
          std::fabs(o.z - 24 - hinge.z - (up.mins.z + up.maxs.z) * 0.5f) <=
              up.maxs.z - up.mins.z + kStepUp)
        ends.push_back(static_cast<int32_t>(n));
    }
    float best = 1e9f;
    NavExtraLink link{};
    for (const int32_t a : feet)
      for (const int32_t c : ends) {
        const sh::Vec3f& from = g.nodes[static_cast<size_t>(a)].origin;
        const sh::Vec3f& to = g.nodes[static_cast<size_t>(c)].origin;
        const float score = length(to - from) + 2 * (aside(from) + aside(to));
        if (score >= best || !walks(from, to)) continue;
        best = score;
        link = {a, c, NavKind::walk, length(to - from) / kRun};
      }
    if (best < 1e9f) {
      links.push_back(link);
      MapNav::Hatch h;
      h.from = link.from;
      h.to = link.to;
      h.door = e;
      h.rest = open;
      h.span = true;
      h.kind = NavKind::walk;
      out.push_back(h);
    }
    swung->solids[at] = rests;
  }
  return out;
}

}  // namespace ge::shooterbots::map_nav_parts
