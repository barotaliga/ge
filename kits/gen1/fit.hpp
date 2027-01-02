// WHETHER A BODY FITS, and the move of one step. Bodies are squares as tall as the world: nothing
// walks over or under another, and only a missile asks for height. A step up of 24 units is
// taken, a higher one blocks, and a body that may not fall keeps from a drop of more than 24.
//
// Trying a place has effects: what may be taken is taken, and a missile or a charging body does
// its harm, even when the place is refused afterwards. What the try found stays in `Level::tried`.
//
// ge:summary Tries a place for a body, moves it there, and settles bodies when a room moves
// ge:keywords fit collision try-move check-position step-up drop blocked cross-line ledge
// ge:keywords fits_at move_to settle room_moved
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#pragma once

#include <algorithm>

#include "gen1/level.hpp"

namespace ge::gen1 {

inline constexpr Fixed kStepUp = from_units(24);  // and the deepest drop a wary body takes
// How far past a body's square others are looked for: none is meant to be wider than this.
inline constexpr Fixed kReach = from_units(32);

// Walls and bodies at (x, y): heights are left to `move_to`.
bool fits_at(Level& level, Body& body, Fixed x, Fixed y);

// Moves the body to (x, y) if it may stand there, and tells the game which lines its middle went
// over, the last one met first. Its z stays: it rises or falls in its own step (step.hpp).
bool move_to(Level& level, Body& body, Fixed x, Fixed y);

// Gives a body the heights round it after a room moved: one that stood on the floor still does.
// False when the gap is now too low for it.
bool settle(Level& level, Body& body);

// Settles every body near a room whose floor or ceiling moved, and hands the ones that no longer
// fit to `squeezed(body)`.
template <class Squeezed>
void room_moved(Level& level, int room, Squeezed&& squeezed) {
  const Grid& grid = level.map.grid;
  const Box& box = level.map.plan.room_groups[size_t(room)].box;
  const int left = std::max(grid_block(box.left - kReach, grid.left), 0);
  const int right = std::min(grid_block(box.right + kReach, grid.left), grid.columns - 1);
  const int bottom = std::max(grid_block(box.bottom - kReach, grid.bottom), 0);
  const int top = std::min(grid_block(box.top + kReach, grid.bottom), grid.rows - 1);
  for (int column = left; column <= right; ++column) {
    for (int row = bottom; row <= top; ++row) {
      for (int i = first_in_block(level, column, row); i != kNone;) {
        Body& body = level.bodies[size_t(i)];
        if (!settle(level, body)) squeezed(body);
        i = body.next;
      }
    }
  }
}

}  // namespace ge::gen1
