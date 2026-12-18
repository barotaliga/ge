// Gear on arrival (arrival_gear.hpp): the share of each ammunition kind a map's monsters leave.
//
// ge:summary Gear on arrival: the share of each ammunition kind kept after a map's monsters
// ge:keywords arrival-gear gear_kept_share kept-share
// ge:skill shooter bots
// ge:test tests/shooters_edge_arrival_gear_test.cpp
#include "shooters_edge/bots/arrival_gear.hpp"

#include <algorithm>

namespace shooters_edge::bots {

double gear_kept_share(std::span<const int> have, std::span<const double> damage, double health) {
  double capacity = 0;
  for (size_t k = 0; k < have.size() && k < damage.size(); k++)
    capacity += static_cast<double>(std::max(have[k], 0)) * damage[k];
  if (health <= 0) return std::max(0.0, 1 - kGearMargin);
  if (capacity <= 0) return 0;
  return std::max(0.0, 1 - health / capacity - kGearMargin);
}

}  // namespace shooters_edge::bots
