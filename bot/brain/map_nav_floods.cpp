// OVER WATER THAT RISES (`flood_nodes`): a pit whose water a mover brings up (waste3's, filled by
// two pumps, the second one on the map before) is a way across once it stands: the nodes of its
// raised top, each joined to its neighbours and to the floor at its edge, all of them shut
// (`NavLink::mover`) until the water is up (way_init locks it). A pit he is in as it floods is
// way_flood.hpp's.
//
// OUT OF LAVA THAT SINKS (`sinking_pools`): a pool of a mover's own lava or slime (fact1's, let
// down by a button) is in none of the map's contents, so its bed read as a floor to walk: its nodes
// are shut until it lies at the bottom.
//
// ge:summary The nav's swim across a pit's water once a mover has raised it
// ge:keywords nav flood_nodes sinking_pools lava-pool map_nav_flood func_water rising-water
// ge:keywords flooded-pit swim-across waste3
// ge:skill shooterbots bots
// ge:test tests/bot_way_flood_test.cpp
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include "bot/brain/beams.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "shooter/pmove.hpp"
#include "shooter/trace.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots::map_nav_parts {

namespace {

using ge::shooter::Vec3f;

constexpr float kCell = 64;       // between two of the top's nodes, units
constexpr float kUnderTop = 24;   // a swimmer's origin with his eyes out of it, under the top
constexpr float kSwim_ups = 150;  // units/s
constexpr float kClimbOut_s = 1;  // out onto the edge
constexpr float kEdgeUp = 40;     // an edge at most this far over the top is climbed onto,
constexpr float kEdgeDown = 40;   // and one at most this far under it swum onto (origins, units)
constexpr float kEdgeBy = 96;     // its floor node this near the swimmer across, units
constexpr float kLip = 8;         // the game's own when the map gives none
constexpr float kBody = 16;       // half a player's width
constexpr float kFeet = 24;       // and his feet under his origin
constexpr float kLeastRise = 64;  // water that rises less is no way across, units
constexpr double kStraightUp = -1, kStraightDown = -2;  // the map's `angle` for a move up or down

float number_of(const EntityBlock& b, const char* key, float otherwise) {
  const char* v = block_value(b, key);
  return v != nullptr ? static_cast<float>(std::atof(v)) : otherwise;
}

// How far over its rest the water `b` comes to stand when it is fired, and whether that is where
// the map drew it (it starts sunk). 0: it does not rise.
float rise_of(const EntityBlock& b, const ModelBox& box, bool& drawn_up) {
  const float far = box.maxs.z - box.mins.z - number_of(b, "lip", kLip);
  const double way = static_cast<double>(number_of(b, "angle", 0));
  drawn_up = start_open(b);
  if (way == (drawn_up ? kStraightDown : kStraightUp)) return far;
  return 0;
}

}  // namespace

std::vector<MapNav::Flood> flood_nodes(const BotView& s, const ge::shooter::MapSpec& spec,
                                       const ge::shooter::MoveWorld& world,
                                       const std::vector<EntityBlock>& blocks, NavGraph& g) {
  std::vector<MapNav::Flood> out;
  std::vector<NavExtraLink> links;
  const size_t floors = g.nodes.size();
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    if (cn == nullptr || std::strcmp(cn, "func_water") != 0 || model == nullptr ||
        model[0] != '*' || block_value(b, "targetname") == nullptr)
      continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    const int ent = edict_of(s, model);
    if (!box.ok || ent < 0) continue;
    bool drawn_up = false;
    const float rise = rise_of(b, box, drawn_up);
    if (rise < kLeastRise) continue;
    const float z = box.maxs.z + (drawn_up ? 0 : rise) - kUnderTop;
    // The top's nodes, a grid from its middle, where a swimmer fits.
    const Vec3f mid = (box.mins + box.maxs) * 0.5f;
    const int nx = static_cast<int>((box.maxs.x - mid.x) / kCell);
    const int ny = static_cast<int>((box.maxs.y - mid.y) / kCell);
    const size_t row = 2 * static_cast<size_t>(nx) + 1;
    std::vector<int32_t> grid(row * (2 * static_cast<size_t>(ny) + 1), -1);
    const auto fits = [&](Vec3f a, Vec3f to) {
      const ge::shooter::HullTrace tr = ge::shooter::player_trace(world, a, to);
      return !tr.startsolid && tr.fraction >= 1;
    };
    const auto join = [&](int32_t a, int32_t to, float time_s) {
      NavExtraLink l;
      l.from = a;
      l.to = to;
      l.kind = NavKind::swim;
      l.time_s = time_s;
      l.mover = ent;
      links.push_back(l);
    };
    MapNav::Flood flood;
    flood.ent = ent;
    flood.drawn_up = drawn_up;
    for (int y = -ny; y <= ny; y++)
      for (int x = -nx; x <= nx; x++) {
        const Vec3f at{mid.x + static_cast<float>(x) * kCell, mid.y + static_cast<float>(y) * kCell,
                       z};
        if (!fits(at, at)) continue;
        NavNode n;
        n.origin = at;
        n.swim = true;
        n.wet = true;
        const int32_t me = static_cast<int32_t>(g.nodes.size());
        g.nodes.push_back(n);
        flood.nodes.push_back(me);
        const size_t cell = static_cast<size_t>(y + ny) * row + static_cast<size_t>(x + nx);
        grid[cell] = me;
        for (const int32_t by : {x > -nx ? grid[cell - 1] : -1, y > -ny ? grid[cell - row] : -1}) {
          if (by < 0 || !fits(at, g.nodes[static_cast<size_t>(by)].origin)) continue;
          join(me, by, kCell / kSwim_ups);
          join(by, me, kCell / kSwim_ups);
        }
        // The floor at its edge: up beside it, then over.
        for (size_t f = 0; f < floors; f++) {
          const NavNode& e = g.nodes[f];
          const float dx = e.origin.x - at.x, dy = e.origin.y - at.y;
          if (e.swim || dx * dx + dy * dy > kEdgeBy * kEdgeBy ||
              e.origin.z > box.maxs.z + (drawn_up ? 0 : rise) + kEdgeUp ||
              e.origin.z < z - kEdgeDown)
            continue;
          const Vec3f over{at.x, at.y, std::fmax(at.z, e.origin.z)};
          if (!fits(at, over) || !fits(over, {e.origin.x, e.origin.y, over.z})) continue;
          const float took = std::sqrt(dx * dx + dy * dy) / kSwim_ups;
          join(me, static_cast<int32_t>(f), took + kClimbOut_s);
          join(static_cast<int32_t>(f), me, took);
        }
      }
    if (!flood.nodes.empty()) out.push_back(std::move(flood));
  }
  if (!out.empty()) g.flood_first = static_cast<int32_t>(floors);
  nav_add_links(g, links);
  return out;
}

std::vector<MapNav::Flood> sinking_pools(const BotView& s, const ge::shooter::MapSpec& spec,
                                         ge::brush::BrushTracer* tracer,
                                         const std::vector<EntityBlock>& blocks,
                                         const NavGraph& g) {
  std::vector<MapNav::Flood> out;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    if (cn == nullptr || std::strcmp(cn, "func_water") != 0 || model == nullptr ||
        model[0] != '*' || block_value(b, "targetname") == nullptr || start_open(b) ||
        static_cast<double>(number_of(b, "angle", 0)) != kStraightDown)
      continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    const int ent = edict_of(s, model);
    if (!box.ok || ent < 0) continue;
    const int burns = ge::shooter::solid_point_contents(
        model_solid(spec, tracer, std::atoi(model + 1), {}), (box.mins + box.maxs) * 0.5f);
    if (burns != ge::shooter::kContentsLava && burns != ge::shooter::kContentsSlime) continue;
    MapNav::Flood pool;
    pool.ent = ent;
    pool.box = {box.mins, box.maxs};
    pool.sinks = box.maxs.z - box.mins.z - number_of(b, "lip", kLip);
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const Vec3f o = g.nodes[n].origin;
      if (o.x > box.mins.x - kBody && o.x < box.maxs.x + kBody && o.y > box.mins.y - kBody &&
          o.y < box.maxs.y + kBody && o.z - kFeet < box.maxs.z && o.z > box.mins.z)
        pool.nodes.push_back(static_cast<int32_t>(n));
    }
    if (pool.sinks > 0 && !pool.nodes.empty()) out.push_back(std::move(pool));
  }
  return out;
}

std::vector<Vec3f> mild_beams(const std::vector<EntityBlock>& blocks) {
  std::vector<Vec3f> out;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* at = block_value(b, "origin");
    Vec3f o;
    if (cn != nullptr && at != nullptr && std::strcmp(cn, "target_laser") == 0 &&
        number_of(b, "dmg", 1) <= kMildBeam && std::sscanf(at, "%f %f %f", &o.x, &o.y, &o.z) == 3)
      out.push_back(o);
  }
  return out;
}

}  // namespace ge::shooterbots::map_nav_parts
