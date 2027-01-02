// The side of a cut and the walk down (tree.hpp).
//
// ge:summary The walk down the tree
// ge:keywords tree side cut walk leaf
// ge:skill gen1
// ge:test tests/gen1_tree_test.cpp
#include "gen1/tree.hpp"

#include "gen1/sides.hpp"

namespace ge::gen1 {

bool left_of_cut(const Branch& cut, Fixed x, Fixed y) {
  return left_of_by_signs(ray_of(cut), x, y);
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
