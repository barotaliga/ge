// Tests: an objective's ground is read off its map, and a player's box is in it or beside it.
//
// ge:summary Tests of Return to Castle Wolfenstein's objective grounds
// ge:keywords test rtcw multiplayer rtcw_grounds rtcw_in_ground objective-ground
// ge:skill shooter
#include "check.hpp"

#include <array>

#include "brush/map.hpp"
#include "shooters_edge/rtcw/client/rtcw_grounds.hpp"

namespace {

namespace cl = shooters_edge::client;

// Part 2 is a box of 100 a side from nought, its far corner in x and y cut off at x + y = 141.
ge::brush::Map hall() {
  ge::brush::Map map;
  map.models.resize(3);
  map.models[2].brush_count = 1;
  constexpr float kCut = 0.70710678F;
  map.planes = {{.n = {1, 0, 0}, .d = 100},      {.n = {-1, 0, 0}, .d = 0},
                {.n = {0, 1, 0}, .d = 100},      {.n = {0, -1, 0}, .d = 0},
                {.n = {0, 0, 1}, .d = 100},      {.n = {0, 0, -1}, .d = 0},
                {.n = {kCut, kCut, 0}, .d = 100}};
  for (uint32_t n = 0; n < map.planes.size(); ++n) map.brush_sides.push_back({.plane = n});
  map.brushes = {{.first_side = 0, .sides = uint32_t(map.planes.size())}};
  map.entities.push_back({.pairs = {{"classname", "trigger_multiple"}, {"model", "*1"}}});
  map.entities.push_back({.pairs = {{"classname", "trigger_objective_info"}, {"model", "*2"}}});
  map.entities.push_back({.pairs = {{"classname", "trigger_objective_info"}, {"model", "*9"}}});
  return map;
}

constexpr float kMins[3] = {-18, -18, -24}, kMaxs[3] = {18, 18, 48};

bool in(const std::vector<cl::RtcwGroundPart>& grounds, int32_t part, std::array<float, 3> at) {
  const float to[3] = {at[0], at[1], at[2]};
  return cl::rtcw_in_ground(grounds, part, to, kMins, kMaxs);
}

}  // namespace

TEST(only_the_objectives_grounds_of_a_map_are_kept) {
  const auto grounds = cl::rtcw_grounds(hall());
  CHECK(grounds.size() == 1);
  CHECK(grounds[0].part == 2 && grounds[0].solids.size() == 1);
}

TEST(a_box_that_reaches_into_a_ground_is_in_it) {
  const auto grounds = cl::rtcw_grounds(hall());
  CHECK(in(grounds, 2, {50, 50, 24}));
  CHECK(in(grounds, 2, {-17, 50, 24}) && !in(grounds, 2, {-19, 50, 24}));
  CHECK(in(grounds, 2, {50, 50, 123}) && !in(grounds, 2, {50, 50, 125}));
  // Past the cut corner, though within the box round it.
  CHECK(!in(grounds, 2, {99, 99, 24}));
  CHECK(!in(grounds, 1, {50, 50, 24}));
}
