// The way through's exits kept shut (way_exits.hpp).
//
// ge:summary Exits shut to his routes: links into a level change's box until it is the step
// ge:keywords way_exit_links way_fall_exits way_shut_exits exit changelevel trigger crossing
// ge:keywords early-exit shaft way_ride_triggers ride route
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include "bot/brain/way_exits.hpp"

#include <algorithm>
#include <cstddef>

#include "bot/brain/pilot_movers.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

namespace {

// A standing player's box about his origin: 16 each way across, 24 below, 32 above.
constexpr float kAcross = 16, kBelow = 24, kAbove = 32;

// Whether origin `p` puts a standing player's box into `lo`..`hi`.
bool in_box(sh::Vec3f p, sh::Vec3f lo, sh::Vec3f hi) {
  return p.x + kAcross > lo.x && p.x - kAcross < hi.x && p.y + kAcross > lo.y &&
         p.y - kAcross < hi.y && p.z + kAbove > lo.z && p.z - kBelow < hi.z;
}

// Whether a player's box carried from `a` to `b` in a straight line passes into `lo`..`hi` (the
// box grown by his and tested against the line: the slabs, axis by axis).
bool sweeps(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi) {
  const float glo[3] = {lo.x - kAcross, lo.y - kAcross, lo.z - kAbove};
  const float ghi[3] = {hi.x + kAcross, hi.y + kAcross, hi.z + kBelow};
  const float pa[3] = {a.x, a.y, a.z}, pb[3] = {b.x, b.y, b.z};
  float t0 = 0, t1 = 1;
  for (int k = 0; k < 3; k++) {
    const float d = pb[k] - pa[k];
    if (d == 0) {
      if (pa[k] <= glo[k] || pa[k] >= ghi[k]) return false;
      continue;
    }
    float ta = (glo[k] - pa[k]) / d, tb = (ghi[k] - pa[k]) / d;
    if (ta > tb) std::swap(ta, tb);
    t0 = std::max(t0, ta);
    t1 = std::min(t1, tb);
    if (t0 >= t1) return false;
  }
  return true;
}

}  // namespace

void way_exit_links(WayThrough& w, const NavGraph& g) {
  w.exit_links.clear();
  for (size_t k = 0; k < w.steps.size(); k++) {
    const WayStep& st = w.steps[k];
    if (!way_exit(st) || st.kind == WayKind::button) continue;  // a button is pressed, not met
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const NavNode& n = g.nodes[a];
      if (in_box(n.origin, st.lo, st.hi)) continue;  // out of the box is no way in
      for (int32_t j = 0; j < n.links; j++) {
        const size_t li = static_cast<size_t>(n.first_link) + static_cast<size_t>(j);
        const sh::Vec3f to = g.nodes[static_cast<size_t>(g.links[li].to)].origin;
        // A draft's flight goes over, not straight: only where it sets him down counts.
        if (g.links[li].updraft && !in_box(to, st.lo, st.hi)) continue;
        if (sweeps(n.origin, to, st.lo, st.hi))
          w.exit_links.push_back(
              {static_cast<int32_t>(li), static_cast<int32_t>(a), static_cast<int32_t>(k)});
      }
    }
  }
}

void way_fall_exits(WayThrough& w, const NavGraph& g, const ge::ai::Search& reach) {
  for (WayStep& st : w.steps) {
    if (st.kind != WayKind::exit || (st.node >= 0 && !st.reach_in)) continue;
    float best = 0;
    int32_t lands = -1;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const NavNode& n = g.nodes[a];
      if (!reach.reached(static_cast<int32_t>(a)) || n.origin.z - kBelow < st.hi.z) continue;
      for (int32_t j = 0; j < n.links; j++) {
        const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(j)];
        const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
        // He falls straight down where he lands: there his box meets the exit's.
        if (l.kind != NavKind::drop || to.z + kAbove > st.lo.z ||
            !in_box({to.x, to.y, st.lo.z}, st.lo, st.hi))
          continue;
        const float dx = to.x - (st.lo.x + st.hi.x) * 0.5f;
        const float dy = to.y - (st.lo.y + st.hi.y) * 0.5f;
        const float d = dx * dx + dy * dy;  // the middle of it, clear of its edges
        if (lands < 0 || d < best) {
          best = d;
          lands = l.to;
        }
      }
    }
    if (lands < 0) continue;
    st.node = lands;
    st.reach_in = false;
  }
}

void way_ride_triggers(WayThrough& w, const NavGraph& g) {
  for (WayStep& st : w.steps) {
    if (st.kind != WayKind::trigger) continue;
    if (st.node >= 0 && in_box(g.nodes[static_cast<size_t>(st.node)].origin, st.lo, st.hi))
      continue;
    int32_t gets_off = -1;
    for (size_t a = 0; a < g.nodes.size() && gets_off < 0; a++) {
      const NavNode& n = g.nodes[a];
      for (int32_t j = 0; j < n.links && gets_off < 0; j++) {
        const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(j)];
        if (l.kind != NavKind::ride || n.stop < 0) continue;
        const NavMover* m = pilot_parts::mover_of(g.movers, l.mover);
        // The next stop alone: past it the ride is no straight line.
        if (m == nullptr || m->stops.empty() ||
            l.stop != static_cast<int32_t>((static_cast<size_t>(n.stop) + 1) % m->stops.size()))
          continue;
        const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
        if (sweeps(n.origin, to, st.lo, st.hi)) gets_off = l.to;
      }
    }
    if (gets_off < 0) continue;
    st.node = gets_off;
    st.reach_in = false;
  }
}

void way_shut_exits(const WayThrough& w, const NavGraph& g, std::vector<NavExtraLink>& shut) {
  for (const WayThrough::ExitLink& x : w.exit_links) {
    if (x.step == w.step) continue;  // the exit he is on is walked into
    const NavLink& l = g.links[static_cast<size_t>(x.link)];
    shut.push_back({x.from, l.to, l.kind, l.time_s});
  }
}

}  // namespace ge::shooterbots
