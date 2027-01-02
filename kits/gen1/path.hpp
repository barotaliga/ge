// A PATH THROUGH THE MAP: what a shot, an aim or a sliding corner meets between two places, nearest
// first. It is walked from block to block over the grid, and a few of its turns are not what
// geometry says: at the corner of four blocks one is missed, a start on a block's edge is pushed a
// unit off it, and a body is its square's diagonal, which a path of exactly one unit up for one
// across runs along and misses.
//
// ge:summary Walks a straight path over the map and hands on lines and bodies, nearest first
// ge:keywords path trace traverse intercept shot-path hitscan grid-walk block-walk nearest-first
// ge:keywords along_path gather_path kpathlines kpathbodies
// ge:skill gen1
// ge:test tests/gen1_path_test.cpp
#pragma once

#include <utility>
#include <vector>

#include "gen1/level.hpp"
#include "gen1/sides.hpp"

namespace ge::gen1 {

inline constexpr unsigned kPathLines = 1;
inline constexpr unsigned kPathBodies = 2;

// Everything `what` names that the path goes over, nearest first; of two as near, the one in the
// earlier block, and lines before bodies. Some lie past the path's end. Returns the path as it was
// walked: places along it are worked out from there.
Ray gather_path(Level& level, const Corner& from, const Corner& to, unsigned what,
                std::vector<Crossing>* out);

// Calls `visit(path, crossing)` for each up to the path's end until one answers false. True when
// none did.
template <class Visit>
bool along_path(Level& level, const Corner& from, const Corner& to, unsigned what, Visit&& visit) {
  // Taken for the walk: a visit may walk a path of its own.
  std::vector<Crossing> met = std::move(level.path_room);
  const Ray path = gather_path(level, from, to, what, &met);
  bool through = true;
  for (const Crossing& c : met) {
    if (c.at > core::kFixedOne) break;
    if (!visit(path, c)) {
      through = false;
      break;
    }
  }
  level.path_room = std::move(met);
  return through;
}

}  // namespace ge::gen1
