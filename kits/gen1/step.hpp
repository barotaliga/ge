// A BODY'S TIC: sideways, then up and down. A body goes its whole speed each tic, at most 30
// units along each axis, in two halves when that is long. Which halves, and how a negative number
// is halved, is as the generation does it: going west or south fast is one long step where east or
// north is two, and recordings depend on it.
//
// A player who is stopped slides along the wall; a missile bursts; any other body stands still.
// Between the two steps a game slows its bodies down by its own rule.
//
// ge:summary One tic of a body: the sideways move, the slide along walls, falling and floating
// ge:keywords step tic xy-movement z-movement momentum slide wall-slide wall-run gravity fall
// ge:keywords float bounce burst sky move_sideways slide_along move_up_down
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#pragma once

#include "gen1/level.hpp"

namespace ge::gen1 {

inline constexpr Fixed kTopSpeed = from_units(30);
inline constexpr Fixed kPull = from_units(1);  // a tic, and twice that in the first
inline constexpr Fixed kFloatSpeed = from_units(4);

// The body may be removed: a missile that meets open sky is.
void move_sideways(Level& level, Body& body);

// The move of a body stopped by a wall, with its whole speed: up to the wall, and the rest along
// it. Leaves the body the speed it slid at.
void slide_along(Level& level, Body& body);

void move_up_down(Level& level, Body& body);

// Stops a missile where it is, and tells the game.
void burst(Level& level, Body& missile);

}  // namespace ge::gen1
