// The harm the nav graph knows: the nodes over lava or slime the map read marks, the links whose
// line passes over such a drop (`brink`), and those with harm a stride to either side
// (`brink_side`), and the walks along a beam with a deep fall either side, so a bot keeps its
// footing near them.
//
// ge:summary The nav graph's brinks: links over or beside lava and slime, marked from the harm
// ge:keywords nav brink brink-side harm lava slime nav_mark_harm nav_mark_side_harm nav_harm_near
// ge:keywords nav_harm_floor drained-tank waste3
// ge:keywords nav_close_harm stranded-top nav_falls_in_harm nav_mark_beams beam narrow-walkway e1m6
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#include <algorithm>
#include <atomic>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

#include "core/math.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kStepHeight = 18;  // the move climbs a step this high without a jump
constexpr float kHarmUnder = 8;    // lava whose floor is this far under a place is a pit beside it
                                   // (e3m2's lies a step down), a pool's own floor is not

float across(Vec3f a, Vec3f b) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  return root_of(dx * dx + dy * dy);
}

// Whether killing box `b` of `g` is off now (`NavGraph::hurt_off`).
bool box_off(const NavGraph& g, const NavBox& b) {
  if (g.hurt_off == nullptr) return false;
  const auto k = static_cast<size_t>(&b - g.hurt_boxes.data());
  return k < g.hurt_off->size() && (*g.hurt_off)[k].load(std::memory_order_relaxed) != 0;
}

}  // namespace

bool nav_harm_near(const NavGraph& g, Vec3f p, float reach) {
  if (g.harm.size() != g.nodes.size() || g.set.spacing <= 0 || g.cols == 0) return false;
  // A killing trigger's box under it: a pit whose floor has its nodes far from the lip (ware1's
  // subway tracks) is as near as its box is.
  for (const NavBox& b : g.hurt_boxes) {
    if (box_off(g, b)) continue;
    const float dx = std::fmax(0.f, std::fmax(b.mins.x - p.x, p.x - b.maxs.x));
    const float dy = std::fmax(0.f, std::fmax(b.mins.y - p.y, p.y - b.maxs.y));
    if (b.maxs.z < p.z - 24 - kHarmUnder && dx * dx + dy * dy <= reach * reach) return true;
  }
  const int32_t ci = static_cast<int32_t>((p.x - g.lo.x) / g.set.spacing);
  const int32_t cj = static_cast<int32_t>((p.y - g.lo.y) / g.set.spacing);
  const int32_t span = static_cast<int32_t>(reach / g.set.spacing) + 1;
  for (int32_t i = ci - span; i <= ci + span; i++) {
    if (i < 0 || i >= g.cols) continue;
    for (int32_t j = cj - span; j <= cj + span; j++) {
      if (j < 0 || j >= g.rows) continue;
      const size_t c =
          static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
      for (int32_t k = 0; k < g.col_n[c]; k++) {
        const auto n = static_cast<size_t>(g.col_first[c]) + static_cast<size_t>(k);
        if (!g.harm[n]) continue;
        const Vec3f o = g.nodes[n].origin;
        if (o.z < p.z - kHarmUnder && across(o, p) <= reach) return true;
      }
    }
  }
  return false;
}

int32_t nav_floor_node(const NavGraph& g, Vec3f p) {
  constexpr float kHigh = 45;  // up or down from the node, units
  if (g.set.spacing <= 0 || g.cols == 0) return -1;
  const auto ci = static_cast<int32_t>((p.x - g.lo.x) / g.set.spacing);
  const auto cj = static_cast<int32_t>((p.y - g.lo.y) / g.set.spacing);
  // Two cells round: a pit's floor by its walls and slopes has no node of its own near (mine4's
  // shaft, the next 40 off, was run off its edge as if it were none).
  float best = 2 * g.set.spacing;
  int32_t node = -1;
  for (int32_t i = std::max(ci - 2, 0); i <= std::min(ci + 2, g.cols - 1); i++) {
    for (int32_t j = std::max(cj - 2, 0); j <= std::min(cj + 2, g.rows - 1); j++) {
      const size_t c =
          static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
      for (int32_t k = 0; k < g.col_n[c]; k++) {
        const auto n = static_cast<size_t>(g.col_first[c]) + static_cast<size_t>(k);
        const Vec3f o = g.nodes[n].origin;
        const float off = across(o, p);
        if (std::fabs(o.z - p.z) > kHigh || off > best || g.nodes[n].swim) continue;
        best = off;
        node = static_cast<int32_t>(n);
      }
    }
  }
  return node;
}

bool nav_harm_floor(const NavGraph& g, Vec3f p) {
  if (g.harm.size() != g.nodes.size()) return false;
  const int32_t n = nav_floor_node(g, p);
  return n >= 0 && g.harm[static_cast<size_t>(n)] != 0;
}

int64_t nav_close_harm(NavGraph& g, std::span<const uint8_t> harm) {
  if (harm.size() != g.nodes.size()) return 0;
  // Each ridden mover with a top node, and whether anyone rides it or leaves it on a clean floor.
  std::vector<int32_t> movers;
  std::vector<uint8_t> clean;
  const auto at = [&](int32_t mover) {
    const auto it = std::find(movers.begin(), movers.end(), mover);
    if (it != movers.end()) return static_cast<size_t>(it - movers.begin());
    movers.push_back(mover);
    clean.push_back(0);
    return movers.size() - 1;
  };
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const auto to = static_cast<size_t>(
          g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)].to);
      const int32_t up = g.nodes[to].ride;
      if (up == n.ride) continue;  // across one top, or off every one
      if (up >= 0 && !harm[a]) clean[at(up)] = 1;
      if (n.ride >= 0 && !harm[to]) clean[at(n.ride)] = 1;
    }
  }
  std::vector<NavExtraLink> cut, kept;
  const int64_t closed = nav_close_entries(g, harm, &cut);
  for (const NavExtraLink& l : cut) {
    const int32_t top = g.nodes[static_cast<size_t>(l.from)].ride;
    if (top >= 0 && !clean[at(top)]) kept.push_back(l);
  }
  if (!kept.empty()) nav_add_links(g, kept);
  return closed - static_cast<int64_t>(kept.size());
}

bool nav_hurt_at(const NavGraph& g, Vec3f p) {
  for (const NavBox& b : g.hurt_boxes)
    if (!box_off(g, b) && p.x + 16 > b.mins.x && p.x - 16 < b.maxs.x && p.y + 16 > b.mins.y &&
        p.y - 16 < b.maxs.y && p.z + 32 > b.mins.z && p.z - 24 < b.maxs.z)
      return true;
  return false;
}

bool nav_hurt_under(const NavGraph& g, Vec3f p, float floor_z) {
  return std::any_of(g.hurt_boxes.begin(), g.hurt_boxes.end(), [&](const NavBox& b) {
    return !box_off(g, b) && p.x > b.mins.x && p.x < b.maxs.x && p.y > b.mins.y && p.y < b.maxs.y &&
           b.maxs.z < p.z && b.maxs.z > floor_z;
  });
}

int64_t nav_mark_harm(NavGraph& g, std::span<const uint8_t> harm, float reach) {
  if (harm.size() != g.nodes.size()) return 0;
  g.harm.assign(harm.begin(), harm.end());
  int64_t marked = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if ((l.kind != NavKind::walk && l.kind != NavKind::drop) || harm[a] ||
          harm[static_cast<size_t>(l.to)])
        continue;
      // Along the link every 16 units, at the higher end's height (a drop's lip is its start).
      const Vec3f A = n.origin, B = g.nodes[static_cast<size_t>(l.to)].origin;
      const float len = across(A, B);
      const int steps = 1 + static_cast<int>(len / 16);
      for (int q = 0; q <= steps && !l.brink; q++) {
        const float f = static_cast<float>(q) / static_cast<float>(steps);
        const Vec3f p{A.x + (B.x - A.x) * f, A.y + (B.y - A.y) * f, A.z > B.z ? A.z : B.z};
        l.brink = nav_harm_near(g, p, reach);
      }
      if (l.brink) marked++;
    }
  }
  return marked;
}

namespace {

// Whether the player's box swept from `p` to `to` (stopped by a wall; a stair's step climbed: the
// sweep tried a step and two higher too, the furthest kept), then dropped to the floor (400 units
// at most), stands in lava or slime.
bool side_falls_in_(const MoveWorld& w, Vec3f p, Vec3f to) {
  HullTrace go;
  go.fraction = -1;
  for (const float up : {0.f, kStepHeight, 2 * kStepHeight}) {
    const HullTrace t = player_trace(w, {p.x, p.y, p.z + up}, {to.x, to.y, p.z + up});
    if (!t.startsolid && !t.allsolid && t.fraction > go.fraction + 0.01f) go = t;
    if (go.fraction >= 1) break;
  }
  if (go.fraction < 0) return false;
  const Vec3f e = go.endpos;
  const HullTrace down = player_trace(w, e, {e.x, e.y, e.z - 400});
  if (down.fraction >= 1 || down.startsolid) return false;
  const int c =
      water_contents(w, {down.endpos.x, down.endpos.y, down.endpos.z + kPlayerMins.z + 2});
  return c == kContentsLava || c == kContentsSlime;
}

}  // namespace

namespace {

constexpr float kBeamHold = 10;    // a beam's floor this near the box's middle holds it, units
constexpr float kBeamEdge_s = 10;  // a walk hanging off a beam's edge costs this more, s

// How far the player's box at `p` moves along `dir` (flat, unit) before the floor under it
// comes down more than `deep` (or meets none in 400 units), in 4-unit steps up to `most`; -1 when a
// wall stops it first or it stands all the way.
float side_room_(const MoveWorld& w, Vec3f p, float dx, float dy, float deep, float most) {
  constexpr float kStep = 4;
  for (int i = 0; static_cast<float>(i) * kStep <= most; i++) {
    const float d = static_cast<float>(i) * kStep;
    const Vec3f at{p.x + dx * d, p.y + dy * d, p.z};
    if (d > 0 && player_trace(w, p, at).fraction < 1) return -1;
    const HullTrace down = player_trace(w, at, {at.x, at.y, at.z - 400});
    if (down.startsolid) return -1;
    if (down.fraction >= 1 || p.z - down.endpos.z > deep) return d;
  }
  return -1;
}

// Whether the floor stands within a step under the feet of a player at `o` within `kBeamHold` of
// the middle of the box (points traced down from its feet: its middle and 8 round it).
bool on_floor_(const MoveWorld& w, Vec3f o) {
  const float feet = o.z + kPlayerMins.z;
  for (const float dx : {0.f, -kBeamHold, kBeamHold})
    for (const float dy : {0.f, -kBeamHold, kBeamHold}) {
      const HullTrace t =
          point_trace(w, {o.x + dx, o.y + dy, feet + 1}, {o.x + dx, o.y + dy, feet - kStepHeight});
      if (!t.startsolid && t.fraction < 1) return true;
    }
  return false;
}

}  // namespace

int64_t nav_mark_beams(NavGraph& g, const MoveWorld& world, float width, float deep) {
  int64_t marked = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      const Vec3f A = n.origin, B = g.nodes[static_cast<size_t>(l.to)].origin;
      // A jump come down on a beam's edge over a deep fall slides off it: priced as a walk hanging
      // there is (e4m2's hall of beams, landed on with 2 units under the box).
      if (l.kind == NavKind::jump && !on_floor_(world, B) &&
          point_trace(world, B, {B.x, B.y, B.z + kPlayerMins.z - deep}).fraction >= 1)
        l.time_s += kBeamEdge_s;
      if (l.kind != NavKind::walk || l.brink_side || std::fabs(B.z - A.z) > kStepHeight) continue;
      const float len = across(A, B);
      if (len < 1) continue;
      const float rx = (B.y - A.y) / len, ry = -(B.x - A.x) / len;
      const int steps = 1 + static_cast<int>(len / 16);
      bool beam = false;
      for (int q = 0; q <= steps && !beam; q++) {
        const float f = static_cast<float>(q) / static_cast<float>(steps);
        const Vec3f p{A.x + (B.x - A.x) * f, A.y + (B.y - A.y) * f, A.z + (B.z - A.z) * f};
        // Across the walk, and along each axis (a walk across a beam's arm, diagonal off its
        // corner, crosses the arm: the arm's narrow way is along an axis, not across the walk).
        for (const auto& [dx, dy] : {std::pair{rx, ry}, std::pair{1.f, 0.f}, std::pair{0.f, 1.f}}) {
          const float right = side_room_(world, p, dx, dy, deep, width);
          const float left = right < 0 ? -1 : side_room_(world, p, -dx, -dy, deep, width);
          beam = beam || (right >= 0 && left >= 0 && right + left <= width);
        }
      }
      if (!beam) continue;
      l.brink_side = true;
      marked++;
      // On the beam's edge: a walk the box makes hanging off the beam by a few units (a diagonal
      // across its corner) is a way no pilot holds; it costs `kBeamEdge_s` more.
      bool held = true;
      for (int q = 0; q <= steps && held; q++) {
        const float f = static_cast<float>(q) / static_cast<float>(steps);
        held =
            on_floor_(world, {A.x + (B.x - A.x) * f, A.y + (B.y - A.y) * f, A.z + (B.z - A.z) * f});
      }
      if (!held) l.time_s += kBeamEdge_s;
    }
  }
  nav_links_changed(g);  // the beams' edges priced up in place
  return marked;
}

bool nav_falls_in_harm(const MoveWorld& world, Vec3f p, Vec3f to) {
  return side_falls_in_(world, p, to);
}

bool nav_on_mover_top(std::span<const NavMover> now, Vec3f p) {
  constexpr float kOn = 8;      // the box this far over its edge stands on it, units
  constexpr float kFeet = 24;   // the origin this far over the feet
  constexpr float kUnder = 24;  // and the top this far under the feet still under them (a step)
  const float feet = p.z - kFeet;
  for (const NavMover& m : now)
    if (p.x > m.absmin.x - kOn && p.x < m.absmax.x + kOn && p.y > m.absmin.y - kOn &&
        p.y < m.absmax.y + kOn && m.absmax.z <= feet + kStepHeight && m.absmax.z >= feet - kUnder)
      return true;
  return false;
}

int64_t nav_mark_side_harm(NavGraph& g, const MoveWorld& world, float side, float near) {
  if (g.harm.size() != g.nodes.size()) return 0;
  int64_t marked = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    if (g.harm[a] || !nav_harm_near(g, n.origin, near)) continue;
    for (int32_t k = 0; k < n.links; k++) {
      NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if ((l.kind != NavKind::walk && l.kind != NavKind::drop) || g.harm[static_cast<size_t>(l.to)])
        continue;
      const Vec3f A = n.origin, B = g.nodes[static_cast<size_t>(l.to)].origin;
      const float len = across(A, B);
      if (len < 1) continue;
      // Across the link: its right hand, flat.
      const float rx = (B.y - A.y) / len, ry = -(B.x - A.x) / len;
      const int steps = 1 + static_cast<int>(len / 16);
      for (int q = 0; q <= steps && !l.brink_side; q++) {
        const float f = static_cast<float>(q) / static_cast<float>(steps);
        // A step over the line's height: over a ramp's rise and a stair's tread.
        const Vec3f p{A.x + (B.x - A.x) * f, A.y + (B.y - A.y) * f,
                      A.z + (B.z - A.z) * f + kStepHeight};
        for (const float s : {side, -side})
          if (!l.brink_side && side_falls_in_(world, p, {p.x + rx * s, p.y + ry * s, p.z}))
            l.brink_side = true;
      }
      if (l.brink_side) marked++;
    }
  }
  return marked;
}

}  // namespace ge::shooterbots
