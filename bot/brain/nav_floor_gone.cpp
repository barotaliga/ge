// Where a floor door has slid away for good (map_nav.hpp `NavBridge::for_good`): the nav is built
// with it at rest, so its nodes stand on it. Away, some of its floor is still there under it (the
// slab lay flush in a trench: a step lower, walked on as before), some is a pit, and some is left
// a trench too deep to step out of but shallow enough to jump out of. Each link on its nodes is
// proven again with the slab out of the world, from the floor that is left.
//
// ge:summary The links over a floor door gone for good: the lost ones and the jumps out it leaves
// ge:keywords nav_floor_gone floor-door slab trench gone for-good lost jump-out bridge
// ge:keywords e4m5 func_door
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <memory>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "shooter/hull.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kFloorLeft = 48;  // a floor this far under a node is still its floor, units
constexpr float kJumpOver = 128;  // the way over a trench is jumped at most this far, units

bool linked(const NavGraph& g, int32_t from, int32_t to) {
  const NavNode& n = g.nodes[static_cast<size_t>(from)];
  for (int32_t k = 0; k < n.links; k++)
    if (g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)].to == to) return true;
  return false;
}
bool linked(const std::vector<NavExtraLink>& links, int32_t from, int32_t to) {
  return std::any_of(links.begin(), links.end(),
                     [&](const NavExtraLink& l) { return l.from == from && l.to == to; });
}
bool near(ge::shooter::Vec3f a, ge::shooter::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y;
  return dx * dx + dy * dy <= kJumpOver * kJumpOver;
}

}  // namespace

int64_t nav_floor_gone(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                       const NavSettings& set, std::vector<NavBridge>& bridges, NavGraph& g) {
  namespace sh = ge::shooter;
  std::vector<NavExtraLink> links;
  for (NavBridge& br : bridges) {
    if (!br.floor || !br.for_good || br.floor_solid <= 0 || br.nodes.empty()) continue;
    const auto away = std::make_unique<sh::MoveWorld>(world);
    away->solids[br.floor_solid] = away->solids[--away->count];
    std::vector<uint8_t> on(g.nodes.size(), 0);
    for (const int32_t n : br.nodes) on[static_cast<size_t>(n)] = 1;
    // Where a player over node `n` stands without it; false: over a pit.
    const auto left = [&](int32_t n, sh::Vec3f& at) {
      at = g.nodes[static_cast<size_t>(n)].origin;
      if (on[static_cast<size_t>(n)] == 0) return true;
      const sh::HullTrace down = sh::player_trace(*away, at, {at.x, at.y, at.z - kFloorLeft});
      if (down.startsolid || down.fraction >= 1) return false;
      at = down.endpos;
      return true;
    };
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const NavNode& n = g.nodes[a];
      for (int32_t k = 0; k < n.links; k++) {
        const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
        if ((on[a] == 0 && on[static_cast<size_t>(l.to)] == 0) || l.mover >= 0 || l.teleport)
          continue;
        const int32_t from = static_cast<int32_t>(a);
        sh::Vec3f A, B;
        if (left(from, A) && left(l.to, B) &&
            prove_link(*away, move, A, B, l.kind, l.speed, set).reached)
          continue;
        br.lost.push_back({from, l.to, l.kind, l.time_s});
      }
    }
    // The jumps out of what it leaves: past each walk lost, from its start or a node before it to
    // its end or a node after it. Never on a pair that has a link: a link is shut by its two ends.
    const auto jump_out = [&](int32_t from, int32_t to) {
      if (from == to || linked(g, from, to) || linked(br.gone, from, to)) return;
      sh::Vec3f A, B;
      if (!left(from, A) || !left(to, B) || !near(A, B)) return;
      const NavProof up = prove_link(*away, move, A, B, NavKind::jump, 0, set);
      if (!up.reached) return;
      NavExtraLink l{from, to, NavKind::jump, up.time_s};
      for (const NavMover& m : g.movers)  // through a doorway: the door's own way too
        if (up.lo.x <= m.absmax.x && up.lo.y <= m.absmax.y && up.lo.z <= m.absmax.z &&
            m.absmin.x <= up.hi.x && m.absmin.y <= up.hi.y && m.absmin.z <= up.hi.z) {
          l.mover = m.ent;
          break;
        }
      br.gone.push_back(l);
    };
    for (const NavExtraLink& l : br.lost) {
      if (l.kind != NavKind::walk) continue;
      const NavNode& b = g.nodes[static_cast<size_t>(l.to)];
      for (int32_t k = 0; k < b.links; k++)
        jump_out(l.from, g.links[static_cast<size_t>(b.first_link) + static_cast<size_t>(k)].to);
      for (const NavExtraLink& in : br.lost)  // and over the whole of it
        if (in.to == l.from) jump_out(in.from, l.to);
    }
    // Off what a slab leaves sticking out over a pit (the last map's lid slides in all but a lip 8
    // wide): whoever stands there steps or jumps off it as he would off the whole of it.
    std::erase_if(br.lost, [&](const NavExtraLink& l) {
      sh::Vec3f at;
      return on[static_cast<size_t>(l.from)] != 0 && on[static_cast<size_t>(l.to)] == 0 &&
             !left(l.from, at);
    });
    links.insert(links.end(), br.gone.begin(), br.gone.end());
  }
  if (!links.empty()) nav_add_links(g, links);
  return static_cast<int64_t>(links.size());
}

}  // namespace ge::shooterbots
