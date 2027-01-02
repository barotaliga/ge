// WHICH ROOM A PLACE IS IN: the walk down a map's tree, and the test for the side of a cut it
// asks at each branch. The test is the tree's own, to the bit: where a place lies exactly on a
// cut, and where a product loses its fraction, decides which room a thing stands in. A body that
// crosses a map line is told by another test, which has no shortcut by signs.
//
// ge:summary The leaf and the room a place is in, by the tree's own side-of-a-cut test
// ge:keywords tree walk leaf room-at point-in-room side-of-line branch cut node leaf_at room_at
// ge:keywords left_of_cut
// ge:skill gen1
// ge:test tests/gen1_tree_test.cpp
#pragma once

#include "gen1/fixed.hpp"
#include "gen1/map.hpp"

namespace ge::gen1 {

// Whether (x, y) lies on the left of a branch's cut: child [1]. A place on a slanting cut does.
bool left_of_cut(const Branch& cut, Fixed x, Fixed y);
// The leaf that holds (x, y); every place is in one, outside the map's walls too.
int leaf_at(const Map& map, Fixed x, Fixed y);
inline int room_at(const Map& map, Fixed x, Fixed y) {
  return map.leaves[size_t(leaf_at(map, x, y))].room;
}

}  // namespace ge::gen1
