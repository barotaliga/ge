// The platforms that come up through a floor: a moving platform whose track runs straight up past
// a floor (or a pool's water) carries whoever stands over its way, though its own top never stands
// where it could be walked onto: at the foot of its run it lies under the floor. The build's
// platforms are boarded only at their stops, so such a run had nodes at its top and none at its
// foot (e4m1's flooded room, whose platform is the one way up out of it to the flood gates'
// button). Each floor and water node over such a run is joined by a ride to the platform's top at
// the run's upper stop: he waits there and is lifted.
//
// ge:summary Rides on a platform that rises through the floor or water he stands in: lifted by it
// ge:keywords nav lifted platform func-train rises through-floor wait-over ride nav_add_lifted e4m1
// ge:skill shooterbots
// ge:test tests/shooterbots_nav_gaps_test.cpp
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/math.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

int32_t nav_add_lifted(NavGraph& g) {
  constexpr float kPlumb = 1;       // a run this near straight up, units across
  constexpr float kStep = 18;       // boarded at a stop this near level: the build's own links
  constexpr float kHeadroom = 56;   // a node this far under the upper stop still rides
  constexpr float kWaitShare = .5;  // of the platform's round, waited for on average
  std::vector<NavExtraLink> links;
  for (const NavMover& m : g.movers) {
    if (!moving_platform(m) || elevator(m)) continue;
    const size_t ns = m.stops.size();
    const float speed = m.speed > 0 ? m.speed : 100.f;
    float round_s = 0;
    for (size_t k = 0; k < ns; k++) {
      const Vec3f d = m.stops[(k + 1) % ns] - m.stops[k];
      round_s += root_of(dot(d, d)) / speed + (k < m.stop_wait_s.size() ? m.stop_wait_s[k] : 0.f);
    }
    for (size_t k = 0; k < ns; k++) {
      const size_t up = (k + 1) % ns;
      const Vec3f run = m.stops[up] - m.stops[k];
      if (std::fabs(run.x) > kPlumb || std::fabs(run.y) > kPlumb || run.z <= kHeadroom) continue;
      const Vec3f lo = m.absmin + (m.stops[k] - m.rest), hi = m.absmax + (m.stops[k] - m.rest);
      const float foot = hi.z - kPlayerMins.z, head = foot + run.z;  // a rider's origin on its top
      std::vector<int32_t> tops;
      for (size_t n = 0; n < g.nodes.size(); n++)
        if (g.nodes[n].mover == m.ent && g.nodes[n].stop == static_cast<int32_t>(up))
          tops.push_back(static_cast<int32_t>(n));
      if (tops.empty()) continue;
      for (size_t n = 0; n < g.nodes.size(); n++) {
        const NavNode& a = g.nodes[n];
        const Vec3f o = a.origin;
        if (a.mover == m.ent || a.stop >= 0 || o.z < foot + kStep || o.z > head - kHeadroom ||
            o.x - lo.x < kPlayerMaxs.x || hi.x - o.x < kPlayerMaxs.x ||
            o.y - lo.y < kPlayerMaxs.y || hi.y - o.y < kPlayerMaxs.y)
          continue;
        int32_t to = tops[0];
        float best = -1;
        for (const int32_t t : tops) {
          const Vec3f d = g.nodes[static_cast<size_t>(t)].origin - o;
          const float dd = d.x * d.x + d.y * d.y;
          if (best >= 0 && dd >= best) continue;
          best = dd;
          to = t;
        }
        NavExtraLink l;
        l.from = static_cast<int32_t>(n);
        l.to = to;
        l.kind = NavKind::ride;
        l.time_s = (head - o.z) / speed + round_s * kWaitShare;
        l.mover = m.ent;
        l.stop = static_cast<int32_t>(up);
        links.push_back(l);
      }
    }
  }
  if (!links.empty()) nav_add_links(g, links);
  return static_cast<int32_t>(links.size());
}

}  // namespace ge::shooterbots
