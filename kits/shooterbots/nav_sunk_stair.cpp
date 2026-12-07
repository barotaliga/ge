// A stair of doors that sink for good (map_nav.hpp `sunk_stair`).
//
// ge:summary Which sinking doors are a stair: three or more of one name sinking by different lips
// ge:keywords sunk_stair sunk_step sinking-stair pillar e1m6 e1m3
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include "shooterbots/map_nav.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "shooterbots/entities.hpp"

namespace ge::shooterbots {

namespace {

constexpr size_t kStairSteps = 3;  // a sunk stair: at least this many steps of one name

}  // namespace

std::vector<uint8_t> sunk_stair(std::span<const EntityBlock* const> steps) {
  std::vector<uint8_t> out(steps.size(), 0);
  for (size_t i = 0; i < steps.size(); i++) {
    const char* name = block_value(*steps[i], "targetname");
    std::vector<std::string> lips;
    for (const EntityBlock* o : steps) {
      const char* on = block_value(*o, "targetname");
      const char* lp = block_value(*o, "lip");
      const std::string lip = lp ? lp : "8";
      if (name && on && std::strcmp(name, on) == 0 &&
          std::find(lips.begin(), lips.end(), lip) == lips.end())
        lips.push_back(lip);
    }
    out[i] = lips.size() >= kStairSteps ? 1 : 0;
  }
  return out;
}

}  // namespace ge::shooterbots
