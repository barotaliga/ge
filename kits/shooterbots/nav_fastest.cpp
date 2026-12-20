// The fastest any link of a nav graph crosses ground, the speed `nav_route`'s heuristic divides
// the straight distance by, kept in the graph between routes (nav.hpp `NavGraph::fastest`).
//
// ge:summary The nav graph's fastest link speed for the route heuristic, kept per graph
// ge:keywords nav nav_fastest nav_links_changed nav_route heuristic route-speed perf
// ge:skill shooterbots bots perf
// ge:test tests/shooterbots_nav_test.cpp
#include <cstdio>
#include <cstdlib>

#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace {

// The distance between two points across the floor (the height set aside).
float floor_distance(Vec3f a, Vec3f b) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  return root_of(dx * dx + dy * dy);
}

double fastest_scan(const NavGraph& g) {
  double fastest = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      const double v =
          floor_distance(n.origin, g.nodes[static_cast<size_t>(l.to)].origin) / l.time_s;
      if (v > fastest) fastest = v;
    }
  }
  return fastest;
}

}  // namespace

double nav_fastest(const NavGraph& g) {
  // Worked out once a graph (a scan of every link, a root each: a quarter of the bots' thinking
  // on dm3 when every route did it).
  if (g.fastest_at != g.links.data() || g.fastest_n != g.links.size() || g.links.empty()) {
    g.fastest = fastest_scan(g);
    g.fastest_at = g.links.data();
    g.fastest_n = g.links.size();
  }
#ifndef NDEBUG
  // A link's time or a node's place changed in place without `nav_links_changed`: the routes
  // would differ from a fresh graph's. Call nav_links_changed(g) after the change.
  if (g.fastest != fastest_scan(g)) {
    std::fprintf(
        stderr,
        "nav_fastest: the kept fastest link (%g units a second) is not the graph's (%g): a link's "
        "time or a node's place changed in place; next: call nav_links_changed(g) after "
        "the change (shooterbots/nav.hpp)\n",
        g.fastest, fastest_scan(g));
    std::abort();
  }
#endif
  return g.fastest;
}

}  // namespace ge::shooterbots
