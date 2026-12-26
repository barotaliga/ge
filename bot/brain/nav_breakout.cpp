// Boxed in by the graph: longer drops and jumps out (nav_breakout.hpp).
//
// ge:summary The longer drops and jumps out of a boxed-in graph, and links added in place
// ge:keywords boxed-in break-out long-drop nav_break_out nav_append_links
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_breakout_test.cpp
#include "bot/brain/nav_breakout.hpp"

#include <algorithm>
#include <cmath>

#include "shooter/framemove.hpp"
#include "shooterbots/nav_columns.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kJumpUpSpeed = 270;   // a jump leaves the ground this fast, units a second
constexpr float kUsualGravity = 800;  // units a second a second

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
  std::vector<int32_t> in, off, harmed;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    if (usable(n))
      (reached[n] ? in : off).push_back(static_cast<int32_t>(n));
    else if (reached[n] && g.nodes[n].mover < 0 && g.nodes[n].ride < 0 && g.nodes[n].stop < 0)
      harmed.push_back(static_cast<int32_t>(n));
  }
  // In a place marked as harm, a pit no way leads out of: from where he is (mine1's beam under its
  // fan, half way down a shaft).
  if (in.empty()) in = harmed;
  out.reached = static_cast<int32_t>(in.size());
  out.unreached = static_cast<int32_t>(off.size());
  // Under a lighter gravity (e1m8's) a jump up runs on a long way before it is as high as its
  // landing: from any nearer he flies into its side (the ledge of e1m8's second button, 156 up:
  // eight jumps from its foot were tried for minutes, and none from across the room).
  const bool light = move.gravity > 0 && move.gravity < kUsualGravity;
  const auto too_near = [&](float rise, float d) {
    const float left = kJumpUpSpeed * kJumpUpSpeed - 2 * move.gravity * (rise - kStepHeight);
    if (!light || rise <= kStepHeight || left <= 0) return false;
    return d < (kJumpUpSpeed - std::sqrt(left)) / move.gravity * move.maxspeed;
  };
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
  // A trap is no landing, unless he starts from one: e3m6 has islands in a lava basin, every one a
  // trap, and the lift out is reached over the next.
  const auto landed = [&](const NavProof& pr, int32_t from) {
    // A jump from deep in water is refused before it is flown: its end is the map's origin, no
    // landing (Quake II's lab: "ways out" of a pool to the hall that lies there, for good).
    if (pr.time_s <= 0) return -1;
    const int32_t q = nav_nearest(g, pr.end);
    if (q < 0 || reached[static_cast<size_t>(q)] || !usable(static_cast<size_t>(q))) return -1;
    if (avoid.size() == g.nodes.size() && avoid[static_cast<size_t>(q)] &&
        !avoid[static_cast<size_t>(from)])
      return -1;
    const Vec3f o = g.nodes[static_cast<size_t>(q)].origin;
    const float dz = pr.end.z - o.z;
    return across_of(pr.end, o) <= 24 && dz <= kStepHeight && dz >= -kStepHeight ? q : -1;
  };
  // A flight under a lighter gravity lasts longer (e1m8's, an eighth: a jump over a wall flies
  // five seconds): the proof's time limit grows with it.
  NavSettings proof = g.set;
  if (light) proof.limit_s *= kUsualGravity / move.gravity;
  std::vector<Vec3f> taken;
  // One landing tried (its pair `p`): whether it was (not skipped as near another or not clear).
  const auto attempt = [&](const Pair& p) {
    const Vec3f from = g.nodes[static_cast<size_t>(p.from)].origin;
    const Vec3f to = g.nodes[static_cast<size_t>(p.to)].origin;
    for (const Vec3f& x : taken) {
      const Vec3f d = x - to;
      if (dot(d, d) < set.spread * set.spread) return false;
    }
    // Up over its rim and across, clear in a straight line: a floor straight over or under
    // another (e1m8's stacked ledges, 0 across) is tried no more, and its try goes to the next.
    if (clear) {
      const Vec3f top{from.x, from.y, std::max(from.z, to.z) + kStepHeight};
      if (!clear(from, top) || !clear(top, to)) return false;
    }
    // No room over his head to rise that high (e1m8's halls under the roof its last button stands
    // on, nearest of all: every try was theirs).
    if (light && to.z - from.z > kStepHeight &&
        player_trace(world, from, {from.x, from.y, to.z}).fraction < 1)
      return false;
    taken.push_back(to);
    out.tried++;
    // Without the room to run up, a hop first: one step and the jump, as off a rim 16 wide along a
    // wall (e3m7's lava room: the run's jump was lined up for in the wall behind to the end of the
    // map). The run stays the last resort: run up to across the line, a wider rim can still make
    // it.
    struct Try {
      NavKind kind;
      float speed;
    };
    const Try tries[] = {{NavKind::drop, 0},
                         {NavKind::jump, kHopRun},
                         {NavKind::jump, kShortRun},
                         {NavKind::jump, move.maxspeed}};
    const bool room = room_to_run_up(world, from, to, g.set.run_up);
    for (const auto& [kind, speed] : tries) {
      if (room && (speed == kHopRun || speed == kShortRun)) continue;
      out.proofs++;
      std::vector<Vec3f> path;
      const NavProof pr = prove_link(world, move, from, to, kind, speed, proof, &path);
      const int32_t q = landed(pr, p.from);
      if (q < 0) continue;
      bool open = true;
      for (size_t i = 0; clear && open && i + 1 < path.size(); i++)
        open = clear(path[i], path[i + 1]);
      if (!open) continue;
      out.links.push_back({p.from, q, kind, pr.time_s + set.cost_s, speed});
      break;
    }
    return true;
  };
  // Under a lighter gravity from far enough off first, then from the nearest.
  std::vector<uint8_t> got(g.nodes.size(), 0);
  // The wanted first: each unreached one, from the reached nodes nearest across within the
  // heights, a few tries each.
  for (int far = light ? 1 : 0; far >= 0; far--)
    for (const int32_t b : set.wanted) {
      if (b < 0 || static_cast<size_t>(b) >= g.nodes.size() || reached[static_cast<size_t>(b)] ||
          (light && far == 0 && got[static_cast<size_t>(b)]))
        continue;
      const Vec3f to = g.nodes[static_cast<size_t>(b)].origin;
      std::vector<Pair> near;
      for (const int32_t a : in) {
        const Vec3f from = g.nodes[static_cast<size_t>(a)].origin;
        const float rise = to.z - from.z;
        if (rise > set.up || rise < -set.down) continue;
        const float d = across_of(from, to);
        if (d <= set.across && (far == 0 || !too_near(rise, d))) near.push_back({d, a, b});
      }
      std::sort(near.begin(), near.end(), [](const Pair& x, const Pair& y) {
        return x.d != y.d ? x.d < y.d : x.from < y.from;
      });
      int k = 0;
      for (const Pair& p : near) {
        if (k >= set.wanted_tries) break;
        taken.clear();  // its tries from different places, all to the one landing
        const size_t had = out.links.size();
        if (!attempt(p)) continue;
        k++;
        out.wanted_tried++;
        if (out.links.size() > had) {
          got[static_cast<size_t>(b)] = 1;
          break;
        }
      }
    }
  taken.clear();
  for (const Pair& p : pairs) {
    if (out.tried >= set.tries + out.wanted_tried) break;
    attempt(p);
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
    l.leave_z = e.leave_z;
    g.links.push_back(l);
    n.links++;
  }
}

std::vector<NavExtraLink> nav_wade_links(const NavGraph& g, std::span<const uint8_t> harm,
                                         std::span<const uint8_t> shallow) {
  std::vector<NavExtraLink> out;
  if (harm.size() != g.nodes.size() || shallow.size() != g.nodes.size()) return out;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    if (harm[a]) continue;
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      const auto to = static_cast<size_t>(l.to);
      if (!harm[to] || !shallow[to] || l.mover >= 0) continue;
      if (l.kind == NavKind::walk || l.kind == NavKind::drop)
        out.push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
    }
  }
  return out;
}

int64_t nav_wade(NavGraph& g, std::span<const NavExtraLink> steps_in,
                 std::span<const uint8_t> shallow, std::span<const uint8_t> reached) {
  constexpr float kWade_s = 3;  // a step in costs this more, so a dry way is taken first
  const size_t nodes = g.nodes.size();
  // (`shallow` read before the swim nodes went in: the nodes past its end are none of it.)
  if (!g.waded.empty() || shallow.size() > nodes || reached.size() != nodes) return 0;
  const bool here = std::any_of(steps_in.begin(), steps_in.end(), [&](const NavExtraLink& l) {
    return reached[static_cast<size_t>(l.from)] != 0;
  });
  if (!here) return 0;
  g.waded.assign(shallow.begin(), shallow.end());
  g.waded.resize(nodes, 0);
  for (size_t n = 0; n < g.harm.size() && n < shallow.size(); n++)
    if (shallow[n]) g.harm[n] = 0;
  std::vector<NavExtraLink> add(steps_in.begin(), steps_in.end());
  for (NavExtraLink& l : add) l.time_s += kWade_s;
  nav_append_links(g, add);
  return static_cast<int64_t>(add.size());
}

}  // namespace ge::shooterbots
