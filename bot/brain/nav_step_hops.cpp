// The low rise a player gets up only by a hop (map_nav.hpp `nav_step_hops`): a ledge no higher than
// a step whose sloped foot is too steep to stand on, so that a walk at it slides back down (the
// hollow boss1's floor plates lie in: with no way up out of it he leapt the lava beside it
// instead). The nav's build tries a jump onto a neighbour only where it stands higher than a step.
//
// ge:summary Hops up a low steep ledge that no walk gets over, for a nav built node to node
// ge:keywords nav_step_hops hop steep slope ledge rise step standing-jump campaign boss1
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
constexpr float kMostRise = 18;  // and one higher than a step has its jumps from the build
constexpr float kHopCosts_s =
    0.5;                         // a hop's price over its flight: harder on the hands than a walk
constexpr float kLongWay_s = 4;  // a way round this quick is taken instead, s
constexpr float kRuns[] = {0, 100, 200};  // the speeds tried, units/s, the surest first

bool leads_to(const NavGraph& g, const NavNode& n, int32_t to) {
  for (int32_t k = 0; k < n.links; k++)
    if (g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)].to == to) return true;
  return false;
}

}  // namespace

int64_t nav_step_hops(const MoveWorld& world, const sh::MoveSettings& move, const NavSettings& set,
                      NavGraph& g) {
  const size_t floors = g.swim_first >= 0 ? static_cast<size_t>(g.swim_first) : g.nodes.size();
  std::vector<NavExtraLink> made;
  ai::Search search;
  const auto hop = [&](int32_t from, int32_t foot, int32_t top) {
    const NavNode& n = g.nodes[static_cast<size_t>(from)];
    if (static_cast<size_t>(from) >= floors || n.mover >= 0 || from == top) return false;
    if (from != foot && !leads_to(g, n, foot)) return false;
    for (const float run : kRuns) {
      const NavProof pr = prove_link(
          world, move, n.origin, g.nodes[static_cast<size_t>(top)].origin, NavKind::jump, run, set);
      if (!pr.reached) continue;
      made.push_back({from, top, NavKind::jump, pr.time_s + kHopCosts_s, run});
      return true;
    }
    return false;
  };
  for (size_t top = 0; top < floors; top++) {
    const NavNode& t = g.nodes[top];
    if (t.mover >= 0) continue;
    // Every walk down off it with no way back up.
    for (int32_t k = 0; k < t.links; k++) {
      const NavLink& down = g.links[static_cast<size_t>(t.first_link) + static_cast<size_t>(k)];
      const NavNode& foot = g.nodes[static_cast<size_t>(down.to)];
      const float rise = t.origin.z - foot.origin.z;
      if (down.kind != NavKind::walk || foot.mover >= 0 || rise < kLeastRise || rise > kMostRise ||
          leads_to(g, foot, static_cast<int32_t>(top)))
        continue;
      // Up beside it in a few strides, as by most such slopes, there is nothing to hop for.
      const NavRoute round = nav_route(g, down.to, static_cast<int32_t>(top), search);
      if (!round.nodes.empty() && round.time_s < kLongWay_s) continue;
      // From a stride back first, on the level: at its very foot his feet are on the slope, where
      // he can neither stop nor turn.
      const Vec3f back = foot.origin + (foot.origin - t.origin);
      const int32_t behind = nav_nearest(g, {back.x, back.y, foot.origin.z});
      for (const int32_t from : {behind, down.to})
        if (from >= 0 && hop(from, down.to, static_cast<int32_t>(top))) break;
    }
  }
  nav_add_links(g, made);
  return static_cast<int64_t>(made.size());
}

}  // namespace ge::shooterbots
