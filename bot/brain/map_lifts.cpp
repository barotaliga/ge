// The falls down a plat's shaft that the first family's plats do not allow (map_nav.hpp
// `cut_lift_falls`): the field that calls the plat runs up its whole shaft, so it rises to meet
// whoever drops in. A way planned down one sent a bot onto its top again and again (e4m8's stair
// of four plats), or had him wait on it for it to go, which it does not with him in its field.
// And the trains that are no ride: a conveyor belt's cars (`belt_car`); and the falls through a
// pillar that sinks when called, told to wait for it (`tag_sunk_falls`). And the rides up on a lift
// that its own field holds down while he is on it (`cut_held_rides`).
//
// ge:summary The map nav's falls down a touch-called plat's shaft, cut; a conveyor belt's cars told
// ge:keywords map_lifts cut_lift_falls plat shaft fall by_touch lift e4m8 belt_car conveyor-belt
// ge:keywords tag_sunk_falls sinking-pillar jail4 cut_held_rides held_down e3m4
// ge:keywords cut_car_walls lift-car railing mine3
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots {

using ge::shooter::Vec3f;

namespace {

// Every link `gone` names, taken out of the graph; how many.
template <typename Gone>
int64_t cut_links(NavGraph& g, const Gone& gone) {
  std::vector<NavLink> links;
  links.reserve(g.links.size());
  int64_t cut = 0;
  for (NavNode& n : g.nodes) {
    const auto first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (gone(n, l))
        cut++;
      else
        links.push_back(l);
    }
    n.first_link = first;
    n.links = static_cast<int32_t>(links.size()) - first;
  }
  g.links = std::move(links);
  return cut;
}

}  // namespace

int64_t cut_lift_falls(NavGraph& g, std::span<const NavMover> movers) {
  constexpr float kInset = 25;  // the field stands this far in from the plat's sides, units
  constexpr float kFall = 40;   // a way down this much or more is a fall
  const auto down_shaft = [&](Vec3f from, Vec3f to) {
    for (const NavMover& m : movers) {
      if (!m.by_touch || m.travel.z < kFall) continue;
      const float top = m.absmax.z + m.travel.z;
      // Into the hole under it, through its slab: only with it up could he, and it is down before
      // he is off it and back (e4m4's: he rode it up and down for a minute at a time).
      constexpr float kIn = 2;  // his box this far in over the slab's edge comes down on it
      if (from.z - 24 > m.absmin.z && to.z + 32 < m.absmin.z && to.x + 16 > m.absmin.x + kIn &&
          to.x - 16 < m.absmax.x - kIn && to.y + 16 > m.absmin.y + kIn &&
          to.y - 16 < m.absmax.y - kIn)
        return true;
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
  return cut_links(g, [&](const NavNode& n, const NavLink& l) {
    const bool flat = l.kind == NavKind::walk || l.kind == NavKind::drop || l.kind == NavKind::jump;
    return flat && down_shaft(n.origin, g.nodes[static_cast<size_t>(l.to)].origin);
  });
}

int64_t cut_held_rides(NavGraph& g, std::span<const NavMover> movers) {
  return cut_links(g, [&](const NavNode&, const NavLink& l) {
    if (l.kind != NavKind::ride) return false;
    return std::ranges::any_of(movers,
                               [&](const NavMover& m) { return m.held_down && m.ent == l.mover; });
  });
}

int64_t cut_car_walls(NavGraph& g, std::span<const LiftCar> cars, std::vector<uint8_t>& walled) {
  walled.assign(g.nodes.size(), 0);
  constexpr float kStep = 18;   // his feet lifted by a step
  constexpr float kUnder = 48;  // the car's floor at most this far under his middle
  // His box in from its sides by a quarter: against a rail he stands clear of it, over it not.
  const Vec3f lo{-12, -12, -24 + kStep}, hi{12, 12, 32};
  int64_t cut = 0;
  for (const LiftCar& car : cars) {
    const auto meets = [&](Vec3f from, Vec3f to) {
      const ge::shooter::HullTrace tr = ge::shooter::solid_box_trace(car.solid, from, lo, hi, to);
      return tr.startsolid || tr.allsolid || tr.fraction < 1;
    };
    const auto rides = [&](const NavNode& n) {
      return n.mover == car.ent && !meets(n.origin, n.origin) &&
             meets(n.origin, n.origin - Vec3f{0, 0, kUnder});
    };
    if (std::ranges::none_of(g.nodes, rides)) continue;
    for (size_t n = 0; n < g.nodes.size(); n++)
      if (g.nodes[n].mover == car.ent && meets(g.nodes[n].origin, g.nodes[n].origin)) walled[n] = 1;
    cut += cut_links(g, [&](const NavNode& n, const NavLink& l) {
      const NavNode& to = g.nodes[static_cast<size_t>(l.to)];
      if (l.kind != NavKind::walk ||
          (l.mover != car.ent && n.mover != car.ent && to.mover != car.ent))
        return false;
      const float top = std::max(n.origin.z, to.origin.z);
      const Vec3f b{to.origin.x, to.origin.y, top};
      // From a node that is in its wall itself he may still leave.
      const Vec3f a{n.origin.x, n.origin.y, top};
      return meets(b, b) || (!meets(a, a) && meets(a, b));
    });
  }
  return cut;
}

int64_t tag_sunk_falls(NavGraph& g, std::span<const NavMover> movers) {
  int64_t told = 0;
  for (const NavMover& m : movers) {
    if (!m.sinks) continue;
    for (const NavNode& n : g.nodes)
      for (int32_t k = 0; k < n.links; k++) {
        NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
        const NavNode& to = g.nodes[static_cast<size_t>(l.to)];
        // (A teleporter's sets him down past whatever stands on the line there: e4m4's floor door.)
        if (l.mover >= 0 || l.teleport || n.mover == m.ent || to.mover == m.ent ||
            (l.kind != NavKind::walk && l.kind != NavKind::drop && l.kind != NavKind::jump) ||
            !pilot_parts::stands_in_fall(n.origin, to.origin, m.absmin + m.travel,
                                         m.absmax + m.travel))
          continue;
        l.mover = m.ent;
        told++;
      }
  }
  return told;
}

bool map_nav_parts::belt_car(const std::vector<EntityBlock>& blocks, const EntityBlock& train) {
  constexpr int kCorners = 32, kTeleport = 1;
  const char* tg = block_value(train, "target");
  bool jumps = false;
  float z = 0;
  for (int k = 0; tg != nullptr && k < kCorners; k++) {
    const EntityBlock* at = nullptr;
    for (const EntityBlock& c : blocks) {
      const char* tn = block_value(c, "targetname");
      if (tn != nullptr && std::strcmp(tn, tg) == 0) at = &c;
    }
    if (at == nullptr || block_value(*at, "origin") == nullptr) return false;
    const float here = origin_of(block_value(*at, "origin")).z;
    if (k > 0 && std::fabs(here - z) > 1) return false;
    z = here;
    const char* flags = block_value(*at, "spawnflags");
    jumps = jumps || (flags != nullptr && (std::atoi(flags) & kTeleport) != 0);
    tg = block_value(*at, "target");
    if (tg != nullptr && std::strcmp(tg, block_value(train, "target")) == 0) break;
  }
  return jumps;
}

}  // namespace ge::shooterbots
