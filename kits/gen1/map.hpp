// A MAP AS ITS FILE HOLDS IT, in one checked view: the rooms and walls (sectors/form.hpp) and
// what this generation's file adds to it: the things that stand in it, the tree it was cut by, the
// table of rooms that never see each other and the grid of blocks. `read_map` (read_map.hpp)
// fills it, so every number here points at something that is there, and what walks a Map needs no
// checks of its own.
//
// What needs rooms and walls alone takes the `Form`. The tree, the grid and the sight table are
// the original games' own way to find things, kept in the file's order because it decides what
// they do: their own move, sight and shots read them.
//
// ge:summary A map as its file holds it: rooms and walls, things, tree, grid and sight table
// ge:keywords map thing seg leaf subsector node tree blockmap grid reject sight-table thing-flags
// ge:keywords mended grid_lines grid_block never_sees
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "sectors/form.hpp"

namespace ge::gen1 {

using core::Fixed;
using sectors::Box;
using sectors::kNone;

// A file's whole units as a place.
constexpr Fixed from_units(int units) { return core::fixed_of(units, core::Over::wrap); }

// Thing flags.
inline constexpr uint32_t kEasy = 1;
inline constexpr uint32_t kMedium = 2;
inline constexpr uint32_t kHard = 4;
inline constexpr uint32_t kWaits = 8;  // hears a shot and still waits until it sees
inline constexpr uint32_t kOnlyNetGames = 16;

struct Thing {
  Fixed x, y;
  int degrees = 0;  // 0 east, 90 north
  int type = 0;
  uint32_t flags = 0;
};

// Where a body made from a thing looks: one of eight ways, and a number between two is the lower.
inline core::Turn thing_turn(const Thing& thing) {
  return core::turn_of_degrees(thing.degrees / 45 * 45);
}

// A piece of a line along a leaf's edge.
struct WallPiece {
  int from = 0, to = 0;
  uint32_t angle = 0;  // a whole turn is 2^32
  int line = 0;
  bool on_back = false;  // runs along the line's back side
  Fixed along;           // how far down the line it starts
};

// A convex piece of a room: a run of wall pieces.
struct Leaf {
  int first = 0, count = 0;
  int room = 0;
};

// What a branch leads to: a leaf or another branch.
struct Child {
  bool leaf = false;
  int index = 0;
};

// A cut through the map: [0] is what lies on its right hand, [1] on its left.
struct Branch {
  Fixed x, y, dx, dy;
  std::array<Box, 2> box;
  std::array<Child, 2> child;
};

// Blocks of 128 units from the bottom left corner; each has a run of `lines`, as the file lists
// them. Map builders start every list with a 0 that the games walk as line 0, so line 0 is tried
// from every block: it is kept, because what a shot meets depends on it.
struct Grid {
  static constexpr int kBlockShift = 7;
  struct Run {
    uint32_t first = 0, count = 0;
  };
  Fixed left, bottom;
  int columns = 0, rows = 0;
  std::vector<Run> blocks;
  std::vector<int> lines;
};

struct Map {
  sectors::Form form;
  std::vector<Thing> things;
  std::vector<WallPiece> pieces;
  std::vector<Leaf> leaves;
  std::vector<Branch> branches;  // the last is the root; none in a map of one leaf
  std::vector<uint8_t> sight;    // a bit for a pair of rooms, the looker's row first
  Grid grid;
  std::vector<std::string> mended;  // what the reader put right, each with its record

  Child root() const {
    return branches.empty() ? Child{true, 0} : Child{false, int(branches.size()) - 1};
  }
};

// The lines that touch a block, in the file's order; none outside the grid.
inline std::span<const int> grid_lines(const Grid& grid, int column, int row) {
  if (column < 0 || row < 0 || column >= grid.columns || row >= grid.rows) return {};
  const Grid::Run& run = grid.blocks[size_t(row) * size_t(grid.columns) + size_t(column)];
  return std::span<const int>(grid.lines).subspan(run.first, run.count);
}
// The column or the row a place is in, from the grid's left or bottom; it may lie outside.
inline int grid_block(Fixed at, Fixed edge) {
  return core::floor_of(at - edge) >> Grid::kBlockShift;
}

// Whether the sight table says nobody in room `looker` can ever see into room `seen`. False
// says nothing: the line of sight is then walked.
inline bool never_sees(const Map& map, int looker, int seen) {
  const size_t bit = size_t(looker) * map.form.rooms.size() + size_t(seen);
  return (map.sight[bit >> 3] >> (bit & 7) & 1) != 0;
}

}  // namespace ge::gen1
