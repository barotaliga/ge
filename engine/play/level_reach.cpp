// The reach list put in order, and its barriers counted.
//
// ge:summary The reach list's definitions: ordered by way, its barriers counted
// ge:keywords level reach order barriers count
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#include "play/level_reach.hpp"

#include <algorithm>
#include <tuple>

namespace ge::play {

std::vector<ReachPlace> by_way(const Reach& reach) {
  std::vector<ReachPlace> out = reach.places;
  std::stable_sort(out.begin(), out.end(), [](const ReachPlace& a, const ReachPlace& b) {
    const bool shut_a = a.way_s < 0, shut_b = b.way_s < 0;
    return std::tie(shut_a, a.way_s, a.name) < std::tie(shut_b, b.way_s, b.name);
  });
  return out;
}

std::vector<Barrier> barriers(const Reach& reach) {
  std::vector<Barrier> out;
  for (const ReachPlace& p : reach.places) {
    if (p.way_s >= 0 || p.shut_by.empty()) continue;
    const std::string& name = p.shut_by.front();
    auto it =
        std::find_if(out.begin(), out.end(), [&](const Barrier& b) { return b.name == name; });
    if (it == out.end()) it = out.insert(out.end(), Barrier{name, 0, ""});
    it->places++;
  }
  for (Barrier& b : out) {
    double quickest = -1;
    for (const ReachPlace& p : reach.places) {
      if (p.way_s < 0 || p.opens != b.name) continue;
      if (quickest >= 0 && p.way_s >= quickest) continue;
      quickest = p.way_s;
      b.opened_by = p.name;
    }
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const Barrier& a, const Barrier& b) { return a.places > b.places; });
  return out;
}

}  // namespace ge::play
