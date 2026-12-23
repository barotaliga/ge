// The falls down a plat's shaft that the first family's plats do not allow (map_nav.hpp
// `cut_lift_falls`): the field that calls the plat runs up its whole shaft, so it rises to meet
// whoever drops in. A way planned down one sent a bot onto its top again and again (e4m8's stair
// of four plats), or had him wait on it for it to go, which it does not with him in its field.
//
// ge:summary The map nav's falls down a touch-called plat's shaft, cut
// ge:keywords map_lifts cut_lift_falls plat shaft fall by_touch lift e4m8
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <utility>
#include <vector>

#include "bot/brain/map_nav.hpp"

namespace ge::shooterbots {

using ge::shooter::Vec3f;

int64_t cut_lift_falls(NavGraph& g, std::span<const NavMover> movers) {
  constexpr float kInset = 25;  // the field stands this far in from the plat's sides, units
  constexpr float kFall = 40;   // a way down this much or more is a fall
  const auto down_shaft = [&](Vec3f from, Vec3f to) {
    for (const NavMover& m : movers) {
      if (!m.by_touch || m.travel.z < kFall) continue;
      const float top = m.absmax.z + m.travel.z;
      // From off it he waits for it to go down: his box clear of its field holds nothing up.
      if (from.x + 16 <= m.absmin.x + kInset || from.x - 16 >= m.absmax.x - kInset ||
          from.y + 16 <= m.absmin.y + kInset || from.y - 16 >= m.absmax.y - kInset)
        continue;
      if (from.z - to.z < kFall || to.z - 24 > top - kFall || to.z + 32 < m.absmin.z) continue;
      if (to.x + 16 > m.absmin.x + kInset && to.x - 16 < m.absmax.x - kInset &&
          to.y + 16 > m.absmin.y + kInset && to.y - 16 < m.absmax.y - kInset)
        return true;
    }
    return false;
  };
  std::vector<NavLink> links;
  links.reserve(g.links.size());
  int64_t cut = 0;
  for (NavNode& n : g.nodes) {
    const auto first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      const bool flat =
          l.kind == NavKind::walk || l.kind == NavKind::drop || l.kind == NavKind::jump;
      if (flat && down_shaft(n.origin, g.nodes[static_cast<size_t>(l.to)].origin)) {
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
