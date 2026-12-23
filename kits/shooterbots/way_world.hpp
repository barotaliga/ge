// THE SHOOTER KIT'S SOLIDS AS A LEVEL FOR THE WAY SEARCH: a move's list of solids
// (shooter/world.hpp), of a map of clip hulls (Quake's) or of brushes (Quake II's and the third
// generation's), asked as way_level.hpp asks. What the list leaves out is open to him; doors and
// boards are left out by who builds it and named as zones.
//
// A clip hull is cut for the standing box alone, so on such a map he never stoops (`way_walker`).
//
// ge:summary The shooter kit's list of solids answered as a level for the way search
// ge:keywords way level adapter move-world clip-hull brushes ladder-bit way_world way_walker
// ge:skill shooterbots shooter
// ge:test tests/shooterbots_way_test.cpp
#pragma once

#include "shooter/pmove.hpp"
#include "shooter/world.hpp"
#include "shooterbots/way_level.hpp"

namespace ge::shooterbots {

struct WayWorld {
  const MoveWorld* world = nullptr;
  const MoveWorld* unbarred = nullptr;  // the same without its bars; null: it has none
  WayWalker body;
  int32_t ladder_surface = 0;  // the surface flags that mark a ladder, for a map that marks sides

  // The level it makes; zones, carries and things are the caller's to add. `this` must outlive it.
  [[nodiscard]] WayLevel level() const;
};

// The body that a move's settings make: its gravity, speeds and water, and the box and the stoop of
// the game it names (`MoveSettings::body`; none: the clip hull's box, no stoop).
WayWalker way_walker(const MoveSettings& set);

}  // namespace ge::shooterbots
