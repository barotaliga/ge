// THE TELEPORTERS OF A MAP'S NAV: the links from where a teleporter's trigger is touched to where
// its destination lets the player go. Quake's and Quake III Arena's trigger brushes and Quake II's
// pads, off the entity text; one the mode left out, or a wall covers, is none.
//
// ge:summary The map nav's teleporters: which are in the game, where each is touched and lands
// ge:keywords map_teleports teleport-links teleport_links teleport_dest walled_off trigger_teleport
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots::map_nav_parts {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

// A teleporter's destination: the first block named `target` of a destination's class, lifted as
// its rules lift it (Quake's 27 units, Quake II's pad 10, Quake III Arena's marked spot 1).
bool teleport_dest(const std::vector<sb::EntityBlock>& blocks, const char* target,
                   sh::Vec3f& dest) {
  for (const sb::EntityBlock& d : blocks) {
    const char* dn = sb::block_value(d, "targetname");
    const char* dc = sb::block_value(d, "classname");
    const char* org = sb::block_value(d, "origin");
    if (!dn || !dc || !org || std::strcmp(dn, target) != 0) continue;
    const bool first = std::strcmp(dc, "info_teleport_destination") == 0;
    const bool pad = std::strcmp(dc, "misc_teleporter_dest") == 0;
    const bool spot = std::strcmp(dc, "target_position") == 0;  // Quake III Arena's own mark
    if (!first && !pad && !spot) continue;
    dest = origin_of(org);
    dest.z += first ? 27.f : pad ? 10.f : 1.f;
    return true;
  }
  return false;
}

// Whether the game spawned the teleporter of block `b` (one the mode or skill leaves out, mintro's
// deathmatch pad under a wall in single player, is none): a live edict whose box is its brush
// model's within 2 units (a trigger keeps its box though the program drops its model), or one
// standing on its pad's centre.
bool teleporter_in_game(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                        const sb::EntityBlock& b, bool client_view) {
  if (client_view) {
    constexpr int kNotInDeathmatch = 2048;
    const char* flags = sb::block_value(b, "spawnflags");
    return !flags || (std::atoi(flags) & kNotInDeathmatch) == 0;
  }
  const char* model = sb::block_value(b, "model");
  const char* org = sb::block_value(b, "origin");
  ModelBox box;
  if (model && model[0] == '*' && std::atoi(model + 1) > 0)
    box = model_box(spec, std::atoi(model + 1));
  const sh::Vec3f o = org ? origin_of(org) : sh::Vec3f{};
  const auto near = [](sh::Vec3f a, sh::Vec3f c, float d) {
    return std::fabs(a.x - c.x) <= d && std::fabs(a.y - c.y) <= d && std::fabs(a.z - c.z) <= d;
  };
  bool any = false;
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free) continue;
    any = true;
    if (box.ok && near(d.absmin, box.mins, 2) && near(d.absmax, box.maxs, 2)) return true;
    // A pad's own row, not a monster or player standing on its centre (rmine1's soldier).
    if (!model && org && d.health <= 0 && d.solid != sh::kSolidSlidebox && near(d.origin, o, 1))
      return true;
  }
  return !any || (model && !box.ok);  // nothing to tell by: it counts
}

// Whether a wall in the game (a `func_wall` whose model an edict of `s` wears) stands flush across
// the face of the teleporter in `box`: e3m4's player-only teleporter behind a wall that only
// deathmatch takes away, which drew his route into the wall for the whole map.
bool walled_off(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                const std::vector<sb::EntityBlock>& blocks, const ModelBox& box) {
  constexpr float kFlush = 8;  // a wall this near its face covers it, units
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || std::strcmp(cn, "func_wall") != 0 || !model || model[0] != '*') continue;
    bool worn = false;
    for (int e = 1; e < s.sv.num_edicts && !worn; e++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      worn = !d.free && d.modelindex > 0 && static_cast<size_t>(d.modelindex) < s.models.size() &&
             s.models[static_cast<size_t>(d.modelindex)] == model;
    }
    const ModelBox w = worn ? model_box(spec, std::atoi(model + 1)) : ModelBox{};
    if (!w.ok || w.mins.z > box.mins.z + 1 || w.maxs.z < box.maxs.z - 1) continue;
    const bool across_x = w.mins.x <= box.mins.x + 1 && w.maxs.x >= box.maxs.x - 1 &&
                          w.maxs.y >= box.mins.y - kFlush && w.mins.y <= box.maxs.y + kFlush;
    const bool across_y = w.mins.y <= box.mins.y + 1 && w.maxs.y >= box.maxs.y - 1 &&
                          w.maxs.x >= box.mins.x - kFlush && w.mins.x <= box.maxs.x + kFlush;
    if (across_x || across_y) return true;
  }
  return false;
}

}  // namespace

std::vector<sb::NavExtraLink> teleport_links(const ge::shooterbots::BotView& s, sb::NavGraph& g,
                                             const ge::shooter::MapSpec& spec,
                                             const std::vector<sb::EntityBlock>& blocks,
                                             const sh::MoveWorld& world, bool client_view) {
  std::vector<sb::NavExtraLink> out;
  for (const sb::EntityBlock& b : blocks) {
    if (!teleporter_in_game(s, spec, b, client_view)) continue;
    const char* cn = sb::block_value(b, "classname");
    const char* target = sb::block_value(b, "target");
    if (!cn || !target || sb::block_value(b, "targetname")) continue;
    // Where it is touched: a trigger brush's box, or the box over a pad's centre.
    ModelBox box;
    if (std::strcmp(cn, "trigger_teleport") == 0) {
      const char* model = sb::block_value(b, "model");
      if (!model || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
      box = model_box(spec, std::atoi(model + 1));
      if (!box.ok || walled_off(s, spec, blocks, box)) continue;
    } else if (std::strcmp(cn, "misc_teleporter") == 0) {
      const char* org = sb::block_value(b, "origin");
      if (!org) continue;
      const sh::Vec3f o = origin_of(org);
      box.ok = true;
      box.mins = o + sh::Vec3f{-8, -8, 8};
      box.maxs = o + sh::Vec3f{8, 8, 24};
    } else {
      continue;
    }
    // One whose way out rides a train (the last map's round its boss) leads nowhere for good:
    // `way_rift_init` has it.
    const bool rides = std::any_of(blocks.begin(), blocks.end(), [&](const sb::EntityBlock& o) {
      const char* oc = sb::block_value(o, "classname");
      const char* on = sb::block_value(o, "targetname");
      return oc && on && std::strcmp(oc, "misc_teleporttrain") == 0 && std::strcmp(on, target) == 0;
    });
    if (rides) continue;
    sh::Vec3f dest;
    if (!teleport_dest(blocks, target, dest)) continue;
    int32_t to = sb::nav_nearest(g, dest);
    if (to < 0) {  // let go high in the air (e4m5's, 135 over its hall): the floor he falls to
      constexpr float kFall = 1024;
      const sh::HullTrace fall = sh::player_trace(world, dest, {dest.x, dest.y, dest.z - kFall});
      if (!fall.startsolid && fall.fraction < 1) to = sb::nav_nearest(g, fall.endpos);
    }
    if (to < 0) continue;
    // Well into it (kTeleportIn units, where it is that deep): a node that only grazes it leaves
    // him standing a step short.
    constexpr float kTeleportIn = 4;
    const auto deep = [](float lo, float hi) {
      return hi - lo + 32 < 2 * kTeleportIn ? 0.f : kTeleportIn;
    };
    const float ix = deep(box.mins.x, box.maxs.x), iy = deep(box.mins.y, box.maxs.y);
    const size_t had = out.size();
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (o.x + 16 - ix < box.mins.x || o.x - 16 + ix > box.maxs.x || o.y + 16 - iy < box.mins.y ||
          o.y - 16 + iy > box.maxs.y || o.z + 32 < box.mins.z || o.z - 24 > box.maxs.z)
        continue;
      sb::NavExtraLink e{static_cast<int32_t>(a), to, sb::NavKind::walk, 0.1f};
      e.teleport = true;
      out.push_back(e);
    }
    if (out.size() > had) continue;
    // None touches it (a thin one on a pit's end wall, the last node a step short: e1m6's spike
    // pit held him for the whole map): a node of its own where the nearest node within
    // kTeleportReach, walked toward it, first touches it, linked both ways to that node.
    constexpr float kTeleportReach = 64;
    constexpr float kTeleportPad = 12;
    int32_t near = -1;
    float near_d = kTeleportReach;
    sh::Vec3f at;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (o.z + 32 < box.mins.z || o.z - 24 > box.maxs.z) continue;
      const sh::Vec3f p{std::clamp(o.x, box.mins.x - 15, box.maxs.x + 15),
                        std::clamp(o.y, box.mins.y - 15, box.maxs.y + 15), o.z};
      const float dx = p.x - o.x, dy = p.y - o.y;
      const float d = std::sqrt(dx * dx + dy * dy);
      if (d < near_d) {
        near = static_cast<int32_t>(a);
        near_d = d;
        at = p;
      }
    }
    if (near < 0) continue;
    // On into it as far as the wall behind lets him (a thin one stands right before it).
    const sh::Vec3f from = g.nodes[static_cast<size_t>(near)].origin;
    const sh::Vec3f in{
        std::clamp(from.x, box.mins.x - 16 + kTeleportPad, box.maxs.x + 16 - kTeleportPad),
        std::clamp(from.y, box.mins.y - 16 + kTeleportPad, box.maxs.y + 16 - kTeleportPad), from.z};
    const sh::HullTrace go = sh::player_trace(world, at, in);
    if (!go.startsolid) at = go.endpos;
    sb::NavNode pad = g.nodes[static_cast<size_t>(near)];
    pad.origin = at;
    pad.first_link = pad.links = 0;
    const auto id = static_cast<int32_t>(g.nodes.size());
    g.nodes.push_back(pad);
    out.push_back({near, id, sb::NavKind::walk, near_d / 320 + 0.05f});
    out.push_back({id, near, sb::NavKind::walk, near_d / 320 + 0.05f});
    sb::NavExtraLink e{id, to, sb::NavKind::walk, 0.1f};
    e.teleport = true;
    out.push_back(e);
  }
  return out;
}

}  // namespace ge::shooterbots::map_nav_parts
