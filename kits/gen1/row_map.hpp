// A MAP MADE OF ROOMS IN A ROW, for tests and labs that need more rooms than the sample map's two:
// strips side by side from west to east, all as deep, each joined to the next by one or more
// lines. Every room is a rectangle, so the tree is a cut at each joint and the map is as whole as
// one a map builder made: the original games load it too.
//
// The first room's south wall can be cut into 8 unit pieces with kinds of their own, so that one
// map has a line of every kind to set off.
//
// ge:summary Builds a whole map from a row of rooms, with its lines, tree, grid and sight table
// ge:keywords fixture row rooms strips map-builder course test-map row_map rowroom rowjoint
// ge:skill gen1
// ge:test tests/gen1_orders_test.cpp
#pragma once

#include <string>
#include <vector>

#include "gen1/map.hpp"

namespace ge::gen1 {

struct LineKind {
  int kind = 0, tag = 0;
};

struct RowRoom {
  int width = 128;
  int floor = 0, ceiling = 128, light = 160, kind = 0, tag = 0;
  std::string floor_picture = {};  // none is the row's
  // The line to the room before: its lower picture, whether that room is its front, and the kinds
  // of its pieces, from north to south or the other way round; none is one plain piece.
  std::string step = {};
  bool front_is_before = true;
  std::vector<LineKind> joint = {};
};

struct Row {
  std::vector<RowRoom> rooms;
  int depth = 256;
  std::string wall = "WALL_A", switch_wall = "WALL_A";
  std::string floor_picture = "FLOOR_A", ceiling_picture = "CEIL_A", sky = "SKY";
  std::vector<LineKind> south;  // the first room's, 8 units each from the east end
  std::vector<Thing> things;
};

// The joints come first in the map's order of lines, from west to east, and then the south pieces:
// `joint_lines` is how many there are before them.
Map row_map(const Row& row);
int joint_lines(const Row& row);

}  // namespace ge::gen1
