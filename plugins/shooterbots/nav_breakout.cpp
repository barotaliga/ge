// Boxed in by the graph: longer drops and jumps out (nav_breakout.hpp).
//
// ge:summary The longer drops and jumps out of a boxed-in graph, and links added in place
// ge:keywords boxed-in break-out long-drop nav_break_out nav_append_links
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_breakout_test.cpp
#include "shooterbots/nav_breakout.hpp"

#include <algorithm>
#include <cmath>

#include "shooter/framemove.hpp"

namespace ge::shooterbots {

namespace {

float across_of(Vec3f a, Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y;
  return std::sqrt(dx * dx + dy * dy);
}

struct Pair {
  float d;
  int32_t from, to;
};

}  // namespace

NavBreakout nav_break_out(const MoveWorld& world, const MoveSettings& move, const NavGraph& g,
                          std::span<const uint8_t> reached, std::span<const uint8_t> avoid,
                          const std::function<bool(Vec3f, Vec3f)>& clear,
                          const NavBreakoutSettings& set) {
  NavBreakout out;
  if (reached.size() != g.nodes.size()) return out;
  const auto usable = [&](size_t n) {
    const NavNode& nd = g.nodes[n];
    return nd.mover < 0 && nd.ride < 0 && nd.stop < 0 && !nd.swim &&
           (g.harm.empty() || g.harm[n] == 0);
  };
  std::vector<int32_t> in, off;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    if (!usable(n)) continue;
    (reached[n] ? in : off).push_back(static_cast<int32_t>(n));
  }
  out.reached = static_cast<int32_t>(in.size());
  out.unreached = static_cast<int32_t>(off.size());
  // Each unreached floor's nearest reached one across, within the heights.
  std::vector<Pair> pairs;
  for (const int32_t b : off) {
    const Vec3f to = g.nodes[static_cast<size_t>(b)].origin;
    Pair best{-1, -1, b};
    for (const int32_t a : in) {
      const Vec3f from = g.nodes[static_cast<size_t>(a)].origin;
      const float rise = to.z - from.z;
      if (rise > set.up || rise < -set.down) continue;
      const float d = across_of(from, to);
      if (d > set.across || (best.from >= 0 && d >= best.d)) continue;
      best = {d, a, b};
    }
    if (best.from < 0) continue;
    pairs.push_back(best);
    if (out.nearest < 0 || best.d < out.nearest) {
      out.nearest = best.d;
      out.nearest_from = g.nodes[static_cast<size_t>(best.from)].origin;
      out.nearest_to = to;
    }
  }
  std::sort(pairs.begin(), pairs.end(),
            [](const Pair& x, const Pair& y) { return x.d != y.d ? x.d < y.d : x.to < y.to; });
  // Where a proof came down, as an unreached floor node it stands on; -1 none.
  const auto landed = [&](const NavProof& pr) {
    const int32_t q = nav_nearest(g, pr.end);
    if (q < 0 || reached[static_cast<size_t>(q)] || !usable(static_cast<size_t>(q))) return -1;
    if (avoid.size() == g.nodes.size() && avoid[static_cast<size_t>(q)]) return -1;
    const Vec3f o = g.nodes[static_cast<size_t>(q)].origin;
    const float dz = pr.end.z - o.z;
    return across_of(pr.end, o) <= 24 && dz <= kStepHeight && dz >= -kStepHeight ? q : -1;
  };
  std::vector<Vec3f> taken;
  for (const Pair& p : pairs) {
    if (out.tried >= set.tries) break;
    const Vec3f from = g.nodes[static_cast<size_t>(p.from)].origin;
    const Vec3f to = g.nodes[static_cast<size_t>(p.to)].origin;
    bool near = false;
    for (const Vec3f& x : taken) {
      const Vec3f d = x - to;
      near = near || dot(d, d) < set.spread * set.spread;
    }
    if (near) continue;
    taken.push_back(to);
    out.tried++;
    for (const NavKind kind : {NavKind::drop, NavKind::jump}) {
      out.proofs++;
      const float speed = kind == NavKind::jump ? move.maxspeed : 0;
      std::vector<Vec3f> path;
      const NavProof pr = prove_link(world, move, from, to, kind, speed, g.set, &path);
      const int32_t q = landed(pr);
      if (q < 0) continue;
      bool open = true;
      for (size_t i = 0; clear && open && i + 1 < path.size(); i++)
        open = clear(path[i], path[i + 1]);
      if (!open) continue;
      out.links.push_back({p.from, q, kind, pr.time_s + set.cost_s, speed});
      break;
    }
  }
  return out;
}

void nav_append_links(NavGraph& g, std::span<const NavExtraLink> extra) {
  const size_t nodes = g.nodes.size();
  std::vector<uint8_t> moved(nodes, 0);
  std::vector<size_t> order(extra.size());  // by their start, so each node's run is moved once
  for (size_t i = 0; i < order.size(); i++) order[i] = i;
  std::stable_sort(order.begin(), order.end(),
                   [&](size_t x, size_t y) { return extra[x].from < extra[y].from; });
  for (const size_t i : order) {
    const NavExtraLink& e = extra[i];
    if (e.from < 0 || static_cast<size_t>(e.from) >= nodes || e.to < 0 ||
        static_cast<size_t>(e.to) >= nodes)
      continue;
    NavNode& n = g.nodes[static_cast<size_t>(e.from)];
    // Its run moved to the end once, so the new links follow it; the old run's slots stay as
    // they were (a held index still names the same link).
    if (!moved[static_cast<size_t>(e.from)]) {
      moved[static_cast<size_t>(e.from)] = 1;
      const int32_t first = static_cast<int32_t>(g.links.size());
      for (int32_t k = 0; k < n.links; k++)
        g.links.push_back(g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)]);
      n.first_link = first;
    }
    NavLink l;
    l.to = e.to;
    l.kind = e.kind;
    l.time_s = e.time_s;
    l.speed = e.speed;
    l.back = e.back;
    l.pitch = e.pitch;
    l.level = e.level;
    l.lead = e.lead;
    l.combo = e.combo;
    l.updraft = e.updraft;
    l.mover = e.mover;
    l.script = e.script;
    l.teleport = e.teleport;
    l.escape = e.escape;
    l.gap = e.gap;
    l.ladder = e.ladder;
    l.face = e.face;
    g.links.push_back(l);
    n.links++;
  }
}

}  // namespace ge::shooterbots
