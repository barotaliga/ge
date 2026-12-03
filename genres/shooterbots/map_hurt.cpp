// The map nav's killing boxes (genres/shooterbots/map_nav.hpp): the nodes a crusher pins or a
// killing box takes in, the links through a killing box, a current that carries into one, and the
// killing field something removes (`hurt_gate`, the way's gate rather than harm).
//
// ge:summary The map nav's killing boxes: crusher pins, hurt boxes, their links, removable fields
// ge:keywords mark_crusher_harm mark_hurt_harm cut_hurt_links push_carries_into hurt_gate harm
// ge:keywords killing-box trigger-hurt crusher killtarget
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_gates_test.cpp
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

#include "shooterbots/entities.hpp"
#include "shooterbots/map_nav.hpp"

namespace ge::shooterbots {

int64_t mark_crusher_harm(const NavGraph& g, const std::vector<NavMover>& movers,
                          std::vector<uint8_t>& harm) {
  int64_t marked = 0;
  for (const NavMover& mv : movers) {
    if (mv.dmg <= 0 || mv.end_stop < 0 || static_cast<size_t>(mv.end_stop) >= mv.stops.size())
      continue;
    const Vec3f a = mv.stops[static_cast<size_t>(mv.end_stop)] - mv.rest;
    const Vec3f lo = mv.absmin + a, hi = mv.absmax + a;
    for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++) {
      const Vec3f o = g.nodes[n].origin;  // a standing player's box: 16 round, 24 down, 32 up
      if (o.x + 16 > lo.x && o.x - 16 < hi.x && o.y + 16 > lo.y && o.y - 16 < hi.y &&
          o.z + 32 > lo.z && o.z - 24 < hi.z - 1 && harm[n] == 0) {
        harm[n] = 1;
        marked++;
      }
    }
  }
  return marked;
}

bool hurt_gate(std::span<const EntityBlock> blocks, const EntityBlock& b) {
  const char* cn = block_value(b, "classname");
  const char* name = block_value(b, "targetname");
  const char* dmg = block_value(b, "dmg");
  const char* sf = block_value(b, "spawnflags");
  if (!cn || std::strcmp(cn, "trigger_hurt") != 0 || !name || !name[0] || !dmg ||
      std::atof(dmg) < kHurtKills || (sf && (std::atoi(sf) & 1) != 0))
    return false;
  for (const EntityBlock& d : blocks)
    if (const char* kt = block_value(d, "killtarget"); kt && std::strcmp(kt, name) == 0)
      return true;
  return false;
}

int64_t mark_hurt_harm(const NavGraph& g, const std::vector<HurtBox>& boxes,
                       std::vector<uint8_t>& harm) {
  int64_t marked = 0;
  for (const HurtBox& b : boxes)
    for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++) {
      const Vec3f o = g.nodes[n].origin;
      // Across: `kHurtMargin`; round a killing strip in a floor (a box 32 or less high), on the
      // floor round it (feet under its top and a step), `kHurtFloor`: that floor is the pit's.
      const bool low = b.maxs.z - b.mins.z <= 32 && o.z - 24 < b.maxs.z + 18;
      const float m = !b.near ? 0 : low ? kHurtFloor : kHurtMargin;
      const bool near = o.x + 16 + m > b.mins.x && o.x - 16 - m < b.maxs.x &&
                        o.y + 16 + m > b.mins.y && o.y - 16 - m < b.maxs.y && o.z + 32 > b.mins.z;
      // How high over its top: up to `kHurtLip` (the lip round a pit, the slope down into it;
      // a bridge higher over it is free), a wheel's top stood on.
      const float up = b.near ? kHurtLip : kHurtOnTop;
      if (near && o.z - 24 < b.maxs.z + up && harm[n] == 0) {
        harm[n] = 1;
        marked++;
      }
    }
  return marked;
}

bool push_carries_into(const HurtBox& push, int angle, const HurtBox& kill) {
  if (angle < 0 || angle % 90 != 0) return false;  // up, down, or not along an axis
  // The four ways along the floor, a quarter turn apart from +x.
  static constexpr float kWays[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
  const float* way = kWays[(angle / 90) % 4];
  // The box moved on by its own length that way.
  const Vec3f length = push.maxs - push.mins;
  const Vec3f carried{way[0] * length.x, way[1] * length.y, 0};
  const HurtBox landed{push.mins + carried, push.maxs + carried};
  const auto apart = [](float lo, float hi, float other_lo, float other_hi) {
    return lo > other_hi || hi < other_lo;
  };
  return !apart(landed.mins.x, landed.maxs.x, kill.mins.x, kill.maxs.x) &&
         !apart(landed.mins.y, landed.maxs.y, kill.mins.y, kill.maxs.y) &&
         !apart(landed.mins.z, landed.maxs.z, kill.mins.z, kill.maxs.z);
}

int64_t cut_hurt_links(NavGraph& g, const std::vector<HurtBox>& boxes) {
  if (boxes.empty()) return 0;
  const auto meets = [&](Vec3f o) {
    for (const HurtBox& b : boxes)
      if (o.x + 16 > b.mins.x && o.x - 16 < b.maxs.x && o.y + 16 > b.mins.y &&
          o.y - 16 < b.maxs.y && o.z + 32 > b.mins.z && o.z - 24 < b.maxs.z)
        return true;
    return false;
  };
  std::vector<NavLink> links;
  links.reserve(g.links.size());
  int64_t cut = 0;
  for (NavNode& n : g.nodes) {
    const int32_t first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      bool hit = false;
      if (l.kind == NavKind::walk || l.kind == NavKind::drop || l.kind == NavKind::jump) {
        const Vec3f A = n.origin, B = g.nodes[static_cast<size_t>(l.to)].origin;
        const float dx = B.x - A.x, dy = B.y - A.y;
        const int steps = 1 + static_cast<int>((dx < 0 ? -dx : dx) / 16 + (dy < 0 ? -dy : dy) / 16);
        // Across at the higher end's height; a drop anywhere down to its floor's height under
        // the line too (where the floor ends under it is not known here, and a fall carries on
        // only so far: rboss's grinder pit, its strip under the lip, was dropped into).
        const float top = A.z > B.z ? A.z : B.z;
        for (int q = 0; q <= steps && !hit; q++) {
          const float f = static_cast<float>(q) / static_cast<float>(steps);
          hit = meets({A.x + dx * f, A.y + dy * f, top});
          for (float z = top - 32; l.kind == NavKind::drop && !hit && z > B.z - 32; z -= 32)
            hit = meets({A.x + dx * f, A.y + dy * f, z < B.z ? B.z : z});
        }
        // A fall lands past its node: on its floor up to `kDropCarry` on (rboss's grinder pit,
        // its strip 100 units past the ring a drop off the lip was meant for).
        const float len = std::sqrt(dx * dx + dy * dy);
        for (float d = 16; l.kind == NavKind::drop && !hit && len > 1 && d <= kDropCarry; d += 16)
          hit = meets({B.x + dx / len * d, B.y + dy / len * d, B.z});
      }
      if (hit) {
        cut++;
        continue;
      }
      links.push_back(l);
    }
    n.first_link = first;
    n.links = static_cast<int32_t>(links.size()) - first;
  }
  g.links = std::move(links);
  return cut;
}

}  // namespace ge::shooterbots
