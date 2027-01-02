// The walk from block to block and the tests for what a path goes over (path.hpp).
//
// ge:summary The block walk of a path, and where it meets lines and bodies
// ge:keywords path block-walk step crossing diagonal nudge sort
// ge:skill gen1
// ge:test tests/gen1_path_test.cpp
#include "gen1/path.hpp"

#include <algorithm>

namespace ge::gen1 {

namespace {

constexpr int kMostBlocks = 64;
constexpr Fixed kLongPath = from_units(16);

// How a path goes over the blocks along one axis: the way it steps, where it is on the other axis
// (in blocks) when it first leaves its block, and how far it goes there with each block after.
struct Walk {
  int step = 0;
  Fixed next, rise;
};

Walk walk_along(Fixed from, Fixed from_other, Fixed delta, Fixed delta_other, int first, int last) {
  const auto in_blocks = [](Fixed a) { return Fixed{a.raw >> Grid::kBlockShift}; };
  const Fixed into{in_blocks(from).raw & (core::kFixedOne.raw - 1)};
  Walk walk;
  Fixed part = core::kFixedOne;
  if (first == last) {
    walk.rise = from_units(256);
  } else {
    walk.step = last > first ? 1 : -1;
    part = last > first ? core::kFixedOne - into : into;
    walk.rise = quotient(delta_other, size_of(delta));
  }
  walk.next = in_blocks(from_other) + product(part, walk.rise);
  return walk;
}

// A start exactly between two blocks goes a unit into the one after.
Fixed off_the_edge(Fixed at, Fixed edge) {
  constexpr int32_t kWithin = (1 << (core::kFixedBits + Grid::kBlockShift)) - 1;
  return ((at - edge).raw & kWithin) == 0 ? at + core::kFixedOne : at;
}

bool goes_over(const Level& level, const Ray& path, const Line& line) {
  const auto corner = [&](int i) { return level.map.plan.corners[size_t(i)]; };
  if (size_of(path.dx) > kLongPath || size_of(path.dy) > kLongPath) {
    const Corner a = corner(line.from), b = corner(line.to);
    return left_of_path(path, a.x, a.y) != left_of_path(path, b.x, b.y);
  }
  const Ray ray = ray_of(level.map.plan, line);
  return left_of(ray, path.x, path.y) != left_of(ray, path.x + path.dx, path.y + path.dy);
}

// The diagonal of a body's square that lies across the path; along it when dx and dy are equal.
Ray diagonal_of(const Body& body, const Ray& path) {
  const Fixed r = body.radius, side = r + r;
  const bool falls = (path.dx.raw ^ path.dy.raw) > 0;
  return falls ? Ray{body.x - r, body.y + r, side, -side} : Ray{body.x - r, body.y - r, side, side};
}

void add(std::vector<Crossing>* out, Fixed at, int line, int body) {
  if (at.raw >= 0) out->push_back({at, line, body, int(out->size())});
}

void meet_block(Level& level, const Ray& path, int column, int row, unsigned what,
                std::vector<Crossing>* out) {
  if ((what & kPathLines) != 0) {
    for (const int i : grid_lines(level.map.grid, column, row)) {
      if (!first_ask(level, i)) continue;
      const Line& line = level.line(i);
      if (!goes_over(level, path, line)) continue;
      add(out, crossing_at(path, ray_of(level.map.plan, line)), i, kNone);
    }
  }
  if ((what & kPathBodies) == 0) return;
  for (int i = first_in_block(level, column, row); i != kNone;) {
    const Body& body = level.bodies[size_t(i)];
    const Ray across = diagonal_of(body, path);
    if (left_of_path(path, across.x, across.y) !=
        left_of_path(path, across.x + across.dx, across.y + across.dy)) {
      add(out, crossing_at(path, across), kNone, i);
    }
    i = body.next;
  }
}

}  // namespace

Ray gather_path(Level& level, const Corner& from, const Corner& to, unsigned what,
                std::vector<Crossing>* out) {
  const Grid& grid = level.map.grid;
  out->clear();
  next_pass(level);
  Ray path;
  path.x = off_the_edge(from.x, grid.left);
  path.y = off_the_edge(from.y, grid.bottom);
  path.dx = to.x - path.x;
  path.dy = to.y - path.y;

  const Fixed x = path.x - grid.left, y = path.y - grid.bottom;
  int column = grid_block(path.x, grid.left), row = grid_block(path.y, grid.bottom);
  const int last_column = grid_block(to.x, grid.left), last_row = grid_block(to.y, grid.bottom);
  Walk across = walk_along(x, y, path.dx, path.dy, column, last_column);
  Walk up = walk_along(y, x, path.dy, path.dx, row, last_row);
  // Where neither crossing is in this block it is met again: its bodies are then added again.
  for (int i = 0; i < kMostBlocks; ++i) {
    meet_block(level, path, column, row, what, out);
    if (column == last_column && row == last_row) break;
    if (core::floor_of(across.next) == row) {
      across.next += across.rise;
      column += across.step;
    } else if (core::floor_of(up.next) == column) {
      up.next += up.rise;
      row += up.step;
    }
  }
  std::sort(out->begin(), out->end(), [](const Crossing& a, const Crossing& b) {
    return a.at != b.at ? a.at < b.at : a.order < b.order;
  });
  return path;
}

}  // namespace ge::gen1
