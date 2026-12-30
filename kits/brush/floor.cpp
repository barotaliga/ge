// ge:summary The question answered: a small flat box let down a few units, or five cells looked at
// ge:keywords floor-finder floor-under box-trace cell_at footing slope
// ge:skill brush
// ge:test tests/brush_floor_test.cpp
#include "brush/floor.hpp"

#include <algorithm>

#include "brush/survey.hpp"

namespace ge::brush {

namespace {

constexpr float kAsideUnits = 12;  // narrower than any player, so a wall beside him is not met
constexpr float kDownUnits = 5;
// The box starts this far over the soles: positions come rounded, and a sole may be a hair inside.
constexpr float kUpUnits = 2;
constexpr float kLevelest = 0.7f;  // a floor's normal has at least this much up in it

}  // namespace

FloorFinder::FloorFinder(const Map& map, int32_t mask) : map_(&map), mask_(mask) {
  if (map.family == Family::v38 || map.family == Family::v46) tracer_.emplace(map);
}

bool FloorFinder::under(const float soles[3]) {
  if (tracer_) {
    const float from[3] = {soles[0], soles[1], soles[2] + kUpUnits};
    const float to[3] = {soles[0], soles[1], soles[2] - kDownUnits};
    const float lo[3] = {-kAsideUnits, -kAsideUnits, 0}, hi[3] = {kAsideUnits, kAsideUnits, 8};
    const Trace t = tracer_->trace(from, to, lo, hi, mask_);
    return t.start_solid || (t.fraction < 1 && t.plane.n[2] >= kLevelest);
  }
  constexpr float kRound[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  return std::ranges::any_of(kRound, [&](const float(&r)[2]) {
    const float p[3] = {soles[0] + r[0] * kAsideUnits, soles[1] + r[1] * kAsideUnits,
                        soles[2] - kDownUnits};
    return cell_at(*map_, p) == Cell::solid;
  });
}

}  // namespace ge::brush
