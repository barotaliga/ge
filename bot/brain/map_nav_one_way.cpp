// THE DOORS THAT OPEN FROM ONE SIDE (`one_way_links`): a named door that shuts again after its
// wait, and that nothing opens but a trigger lying wholly on one side of it, is a way out only.
// From its other side nobody opens it (q3dm7's into the hall of the red armour: a bot stood before
// it up to a minute and a half at a time). The links into it from that side, for a match's players
// to leave out of their routes (fighter_doors.cpp `watch_bridges`); a campaign's plan works out for
// itself when the trigger is in reach (`way_one_sided`).
//
// ge:summary The nav's links into doors that only a trigger on their far side opens
// ge:keywords nav one_way_links one-way-door one-sided door trigger_multiple func_door exit-only
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"

namespace ge::shooterbots::map_nav_parts {

namespace {

using ge::shooter::Vec3f;

constexpr float kField = 4;    // a trigger's field reaches this far past its box, units
constexpr float kSameBox = 4;  // a mover's box and its door's this near are one's, units

bool is_class(const EntityBlock& b, const char* name) {
  const char* cn = block_value(b, "classname");
  return cn != nullptr && std::strcmp(cn, name) == 0;
}

// The box of the brush model `b` names, not ok without one.
ModelBox own_box(const ge::shooter::MapSpec& spec, const EntityBlock& b) {
  const char* model = block_value(b, "model");
  if (model == nullptr || model[0] != '*') return {};
  return model_box(spec, std::atoi(model + 1));
}

// A door that goes back by itself and that a touch does not open.
bool shuts_again(const EntityBlock& b) {
  const char* wait = block_value(b, "wait");
  const char* flags = block_value(b, "spawnflags");
  return is_class(b, "func_door") && block_value(b, "targetname") != nullptr && !start_open(b) &&
         (wait == nullptr || std::atof(wait) >= 0) &&
         (flags == nullptr || (std::atoi(flags) & kDoorToggle) == 0);
}

// Which side of `door` its openers lie on, along the way through it: -1 the low one, 1 the high
// one, 0 no one side, or something else than a trigger opens it.
int opened_from(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                const char* name, const ModelBox& door, bool thin_x) {
  const auto part = [&](const Vec3f& v) { return thin_x ? v.x : v.y; };
  bool below = false, above = false;
  for (const EntityBlock& b : blocks) {
    const char* target = block_value(b, "target");
    if (target == nullptr || std::strcmp(target, name) != 0) continue;
    const ModelBox field = own_box(spec, b);
    if (!is_class(b, "trigger_multiple") || !field.ok) return 0;
    below = below || part(field.mins) - kField < part(door.mins);
    above = above || part(field.maxs) + kField > part(door.maxs);
  }
  return below == above ? 0 : above ? 1 : -1;
}

}  // namespace

std::vector<NavExtraLink> one_way_links(const NavGraph& g, const ge::shooter::MapSpec& spec,
                                        const std::vector<EntityBlock>& blocks) {
  std::vector<NavExtraLink> out;
  for (const EntityBlock& b : blocks) {
    if (!shuts_again(b)) continue;
    const ModelBox door = own_box(spec, b);
    if (!door.ok) continue;
    const auto mover = std::find_if(g.movers.begin(), g.movers.end(), [&](const NavMover& m) {
      return std::fabs(m.absmin.x - door.mins.x) < kSameBox &&
             std::fabs(m.absmin.y - door.mins.y) < kSameBox &&
             std::fabs(m.absmin.z - door.mins.z) < kSameBox;
    });
    if (mover == g.movers.end() || mover->travel.x != 0 || mover->travel.y != 0) continue;
    const bool thin_x = door.maxs.x - door.mins.x < door.maxs.y - door.mins.y;
    const int side = opened_from(spec, blocks, block_value(b, "targetname"), door, thin_x);
    if (side == 0) continue;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const NavNode& n = g.nodes[a];
      const float at = thin_x ? n.origin.x : n.origin.y;
      if (side > 0 ? at >= (thin_x ? door.mins.x : door.mins.y)
                   : at <= (thin_x ? door.maxs.x : door.maxs.y))
        continue;  // on its triggers' side, or in it
      for (int32_t k = 0; k < n.links; k++) {
        const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
        if (l.mover == mover->ent || g.nodes[static_cast<size_t>(l.to)].mover == mover->ent)
          out.push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
      }
    }
  }
  return out;
}

}  // namespace ge::shooterbots::map_nav_parts
