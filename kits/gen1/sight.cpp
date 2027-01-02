// The look down the tree (sight.hpp).
//
// ge:summary The walk of a look down the tree, its window narrowed at every gap
// ge:keywords sight tree-walk window slope leaf gap
// ge:skill gen1
// ge:test tests/gen1_path_test.cpp
#include "gen1/sight.hpp"

#include <algorithm>

#include "gen1/sides.hpp"

namespace ge::gen1 {

namespace {

struct Look {
  Level& level;
  Ray path;
  Corner end;
  Fixed eye;
  Fixed top, bottom;  // slopes, as the height gained over the whole path
};

bool parted(const Ray& line, const Corner& a, const Corner& b) {
  return side_seen(line, a.x, a.y) != side_seen(line, b.x, b.y);
}

bool past_line(Look& look, const Line& line) {
  const sectors::Form& form = look.level.map.form;
  if (!parted(look.path, form.corners[size_t(line.from)], form.corners[size_t(line.to)])) {
    return true;
  }
  const Ray ray = ray_of(form, line);
  if (!parted(ray, {look.path.x, look.path.y}, look.end)) return true;
  if ((line.flags & sectors::kTwoSided) == 0) return false;
  const Room& front = look.level.room(line.front_room);
  const Room& back = look.level.room(line.back_room);
  const bool step = front.floor.height != back.floor.height,
             lintel = front.ceiling.height != back.ceiling.height;
  if (!step && !lintel) return true;
  const Opening gap = opening_of(look.level, line);
  if (gap.bottom >= gap.top) return false;
  const Fixed at = crossing_at(look.path, ray);
  if (step) look.bottom = std::max(look.bottom, quotient(gap.bottom - look.eye, at));
  if (lintel) look.top = std::min(look.top, quotient(gap.top - look.eye, at));
  return look.top > look.bottom;
}

bool past_leaf(Look& look, const Leaf& leaf) {
  for (int i = leaf.first; i < leaf.first + leaf.count; ++i) {
    const int line = look.level.map.pieces[size_t(i)].line;
    if (first_ask(look.level, line) && !past_line(look, look.level.line(line))) return false;
  }
  return true;
}

// The looker's side of each cut first; the far side only when the look goes there.
bool past(Look& look, const Child& at) {
  const Map& map = look.level.map;
  if (at.leaf) return past_leaf(look, map.leaves[size_t(at.index)]);
  const Branch& branch = map.branches[size_t(at.index)];
  const Ray cut = ray_of(branch);
  const bool left = side_seen(cut, look.path.x, look.path.y) == Seen::left;
  if (!past(look, branch.child[left ? 1 : 0])) return false;
  if (side_seen(cut, look.end.x, look.end.y) == (left ? Seen::left : Seen::right)) return true;
  return past(look, branch.child[left ? 0 : 1]);
}

}  // namespace

bool sees(Level& level, const Body& looker, const Body& seen) {
  if (never_sees(level.map, looker.room, seen.room)) return false;
  next_pass(level);
  const Fixed eye = looker.head() - Fixed{looker.height.raw >> 2};
  Look look{level,
            {looker.x, looker.y, seen.x - looker.x, seen.y - looker.y},
            {seen.x, seen.y},
            eye,
            seen.head() - eye,
            seen.z - eye};
  return past(look, level.map.root());
}

}  // namespace ge::gen1
