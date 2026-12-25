// The rise a player gets up only with a run at it (map_nav.hpp `nav_run_steps`): a ledge's sloped
// foot, too steep to stand on, that a walk begun right before it slides back down and one begun a
// stride earlier goes up (the hollow boss1's floor plates lie in: with no way up on foot he leapt
// the lava beside it instead). The nav's build proves a walk from node to node, each begun at a
// standstill, so it knows the way down such a rise and none up it.
//
// ge:summary Walks up a steep ledge that only a run-up gets over, for a nav built node to node
// ge:keywords nav_run_steps run-up steep slope ledge rise step walk-up campaign boss1
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <span>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kLeastRise = 6;  // units: less than this is no ledge
constexpr float kMostRise = 24;  // and more is a jump's
constexpr float kOnPlace = 4;    // the node sought is this near its place, units each way

bool walks_to(const NavGraph& g, const NavNode& n, int32_t to) {
  for (int32_t k = 0; k < n.links; k++) {
    const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
    if (l.to == to && l.kind == NavKind::walk) return true;
  }
  return false;
}

}  // namespace

int64_t nav_run_steps(const MoveWorld& world, const sh::MoveSettings& move, const NavSettings& set,
                      NavGraph& g) {
  const size_t floors = g.swim_first >= 0 ? static_cast<size_t>(g.swim_first) : g.nodes.size();
  std::vector<NavExtraLink> made;
  for (size_t top = 0; top < floors; top++) {
    const NavNode& t = g.nodes[top];
    if (t.mover >= 0) continue;
    // Every way down off it that has no way back up on foot, and a stride on beyond its foot.
    for (int32_t k = 0; k < t.links; k++) {
      const NavLink& down = g.links[static_cast<size_t>(t.first_link) + static_cast<size_t>(k)];
      const NavNode& foot = g.nodes[static_cast<size_t>(down.to)];
      const float rise = t.origin.z - foot.origin.z;
      if (down.kind != NavKind::walk || foot.mover >= 0 || rise < kLeastRise || rise > kMostRise ||
          walks_to(g, foot, static_cast<int32_t>(top)))
        continue;
      const Vec3f back = foot.origin + (foot.origin - t.origin);
      const int32_t from = nav_nearest(g, {back.x, back.y, foot.origin.z});
      if (from < 0 || static_cast<size_t>(from) >= floors) continue;
      const NavNode& start = g.nodes[static_cast<size_t>(from)];
      const Vec3f off = start.origin - back;
      if (start.mover >= 0 || off.x * off.x > kOnPlace * kOnPlace ||
          off.y * off.y > kOnPlace * kOnPlace || !walks_to(g, start, down.to))
        continue;
      const NavProof pr = prove_link(world, move, start.origin, t.origin, NavKind::walk, 0, set);
      if (pr.reached) made.push_back({from, static_cast<int32_t>(top), NavKind::walk, pr.time_s});
    }
  }
  nav_add_links(g, made);
  return static_cast<int64_t>(made.size());
}

}  // namespace ge::shooterbots
