// A crushing train that comes to rest for good is a floor there (`nav_trap_floors`): r2m2's
// boulder, fired from the ramp down to its pit, rolls in and fills the pit to its rim, the only
// way from the ramp to the hall beside it. As a train it was a moving platform whose last stop's
// top was a ride he walked onto before it came (into the pit, under it for the rest of the map).
//
// ge:summary The nav's trap floors: a crushing train's last stop for good, shut till it comes
// ge:keywords nav trap-floor crusher boulder end-stop nav_trap_floors bridge train-floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include <cstddef>

#include "shooterbots/map_nav.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

int64_t nav_trap_floors(std::vector<NavMover>& movers, MoveWorld& world,
                        std::vector<NavBridge>& bridges) {
  int64_t made = 0;
  for (size_t k = 0; k < movers.size();) {
    const NavMover& m = movers[k];
    const bool trap = m.dmg > 0 && m.end_stop > 0 &&
                      static_cast<size_t>(m.end_stop) < m.stops.size() &&
                      (m.model != nullptr || m.tracer != nullptr);
    if (!trap || world.count >= kMaxSolids) {
      k++;
      continue;
    }
    const Vec3f at = m.stops[static_cast<size_t>(m.end_stop)];
    world.solids[world.count++] = mover_solid(m, at);
    NavBridge br;
    br.ent = m.ent;
    br.spawn = m.rest;
    br.out_at = at;
    br.wait = 0;  // out for good
    bridges.push_back(br);
    movers.erase(movers.begin() + static_cast<std::ptrdiff_t>(k));
    made++;
  }
  return made;
}

}  // namespace ge::shooterbots
