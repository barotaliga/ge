// WHETHER THE WORLD HOLDS UP WHAT STANDS AT A POINT: asked for a figure known only by where its
// soles are (a recording's, another player's), whose game does not say what it stands on.
//
// Maps of the third and fourth families are asked through their solids, by the box trace: floors,
// slopes, detail brushes and curved patches alike. Their cells cannot answer: a cell is solid only
// inside a structural brush, and half a landscape is neither. Families without brushes are asked by
// their cells, which hold all their world. Only the world (model 0): never a lift or a door.
//
// ge:summary Whether a map's world is under a figure's soles: a floor, a slope, a patch, a ledge
// ge:keywords floor-under standing on-ground footing slope terrain curved-patch detail-brush soles
// ge:skill brush
// ge:test tests/brush_floor_test.cpp
#pragma once

#include <cstdint>
#include <optional>

#include "brush/map.hpp"
#include "brush/trace.hpp"

namespace ge::brush {

class FloorFinder {
 public:
  // `map` must outlive it. `mask`: the contents that hold a figure up (its game's bits).
  FloorFinder(const Map& map, int32_t mask);

  // Whether something that can be stood on (no steeper than about 45 degrees) is right under
  // `soles`, or a step to a side of it, as at a ledge. Allocates nothing.
  bool under(const float soles[3]);

 private:
  const Map* map_;
  int32_t mask_;
  std::optional<BrushTracer> tracer_;  // families with brushes
};

}  // namespace ge::brush
