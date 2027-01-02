// WHERE A WALL'S PICTURE HANGS: the height its first row is at, for each part of a side. The
// flags hang a part from the ceiling or stand it on the floor, which is what keeps a door's
// picture on the door as it rises and a wall's picture still as its room moves. The heights are
// handed in because rooms move. A row of the picture is then
// `hang + side.shift_y - height`, in fixed point, and a row past the picture's end repeats.
//
// ge:summary Where wall pictures start: upper, lower, solid middle and see-through middle parts
// ge:keywords wall pegging unpegged upper lower middle grate picture-start row hang texture-offset
// ge:keywords hang_upper hang_lower hang_solid hang_grate
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#pragma once

#include <algorithm>

#include "gen1/plan.hpp"

namespace ge::gen1 {

// The heights of the room on the side looked at, and of the one behind the line.
struct WallHeights {
  Fixed floor = 0, ceiling = 0;
  Fixed back_floor = 0, back_ceiling = 0;
  bool both_sky = false;  // both ceilings are sky: no upper part is drawn between them
};

// The part over the opening: its last row on the opening's top, or its first on the ceiling.
constexpr Fixed hang_upper(uint32_t flags, const WallHeights& h, Fixed picture_height) {
  return (flags & kUpperFromTop) != 0 ? h.ceiling : wrap_add(h.back_ceiling, picture_height);
}
// The part under the opening: its first row on the step, or hung from the ceiling above.
constexpr Fixed hang_lower(uint32_t flags, const WallHeights& h) {
  if ((flags & kLowerFromBottom) == 0) return h.back_floor;
  return h.both_sky ? h.back_ceiling : h.ceiling;
}
// A wall with no opening: its first row on the ceiling, or its last on the floor.
constexpr Fixed hang_solid(uint32_t flags, const WallHeights& h, Fixed picture_height) {
  return (flags & kLowerFromBottom) != 0 ? wrap_add(h.floor, picture_height) : h.ceiling;
}
// A see-through picture in an opening, drawn once: hung from its top, or stood on its bottom.
constexpr Fixed hang_grate(uint32_t flags, const WallHeights& h, Fixed picture_height) {
  return (flags & kLowerFromBottom) != 0 ? wrap_add(std::max(h.floor, h.back_floor), picture_height)
                                         : std::min(h.ceiling, h.back_ceiling);
}

}  // namespace ge::gen1
