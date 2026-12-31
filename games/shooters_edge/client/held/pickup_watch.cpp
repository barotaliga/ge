// The thing just picked up (pickup_watch.hpp).
//
// ge:summary The things in reach kept from frame to frame, and the one gone named
// ge:keywords pickup watch_pickups remix
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_worn_bar_test.cpp
#include "shooters_edge/client/held/pickup_watch.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

void watch_pickups(PickupWatch& w, std::span<const Placed> models,
                   std::span<const std::string> names, const ge::shooter::Vec3f& feet, double t) {
  constexpr float kAcross = 80, kUpDown = 88;  // his box and an item's touching, and a step more
  constexpr float kJumped = 200;               // units in a frame: he was moved, not running
  const auto reached = [&feet](const Placed& p) {
    return std::abs(p.origin.x - feet.x) < kAcross && std::abs(p.origin.y - feet.y) < kAcross &&
           std::abs(p.origin.z - feet.z) < kUpDown;
  };
  w.now.clear();
  for (const Placed& p : models)
    if (p.entity > 0 && p.modelindex > 0 && p.holo_shell <= 0 && reached(p))
      w.now.push_back({p.entity, p.modelindex});
  const bool followed = w.t >= 0 && t >= w.t && std::abs(feet.x - w.feet.x) < kJumped &&
                        std::abs(feet.y - w.feet.y) < kJumped;
  if (followed)
    for (const PickupWatch::Near& was : w.near) {
      const bool still = std::any_of(w.now.begin(), w.now.end(), [&was](const auto& is) {
        return is.entity == was.entity && is.modelindex == was.modelindex;
      });
      // Out of reach is not gone: he, or it, moved on.
      const bool about = std::any_of(models.begin(), models.end(), [&was](const Placed& p) {
        return p.entity == was.entity && p.modelindex == was.modelindex && p.holo_shell <= 0;
      });
      if (still || about || size_t(was.modelindex) >= names.size()) continue;
      w.model = names[size_t(was.modelindex)];
      w.at_s = t;
    }
  std::swap(w.near, w.now);
  w.feet = feet;
  w.t = t;
}

}  // namespace shooters_edge::client
