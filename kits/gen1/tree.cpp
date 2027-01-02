// The side of a cut and the walk down (tree.hpp).
//
// ge:summary The side-of-a-cut test and the walk down the tree
// ge:keywords tree side cut walk leaf fixed-point sign-shortcut
// ge:skill gen1
// ge:test tests/gen1_tree_test.cpp
#include "gen1/tree.hpp"

namespace ge::gen1 {

namespace {

// A cut along an axis: a place at or below it is on the left when the cut runs one way, a place
// past it when it runs the other.
bool left_of_axis(Fixed place, Fixed cut, bool low_is_left, bool high_is_left) {
  return place <= cut ? low_is_left : high_is_left;
}

}  // namespace

bool left_of_cut(const Branch& cut, Fixed x, Fixed y) {
  if (cut.dx.raw == 0) return left_of_axis(x, cut.x, cut.dy.raw > 0, cut.dy.raw < 0);
  if (cut.dy.raw == 0) return left_of_axis(y, cut.y, cut.dx.raw < 0, cut.dx.raw > 0);
  const Fixed right = x - cut.x, up = y - cut.y;
  // The two products of the test have different signs: no need to work them out.
  const bool climb_negative = (cut.dy.raw < 0) != (right.raw < 0);
  const bool reach_negative = (cut.dx.raw < 0) != (up.raw < 0);
  if (climb_negative != reach_negative) return climb_negative;
  const Fixed climb = core::mul({core::floor_of(cut.dy)}, right, core::Over::wrap);
  const Fixed reach = core::mul(up, {core::floor_of(cut.dx)}, core::Over::wrap);
  return reach >= climb;
}

int leaf_at(const Map& map, Fixed x, Fixed y) {
  Child at = map.root();
  while (!at.leaf) {
    const Branch& cut = map.branches[size_t(at.index)];
    at = cut.child[left_of_cut(cut, x, y) ? 1 : 0];
  }
  return at.index;
}

}  // namespace ge::gen1
