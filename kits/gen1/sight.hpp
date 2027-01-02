// WHO SEES WHOM: a straight look from three quarters of a body's height to any part of another.
// The map's table of rooms that never see each other answers first; then the look goes down the
// map's tree, and every gap it passes narrows what is left between the highest and the lowest it
// can reach. Bodies never stand in the way, and where the looker faces is the game's to ask.
//
// ge:summary Whether one body can see any part of another past the map's walls and steps
// ge:keywords sight see line-of-sight check-sight reject visible look eye sees
// ge:skill gen1
// ge:test tests/gen1_path_test.cpp
#pragma once

#include "gen1/level.hpp"

namespace ge::gen1 {

bool sees(Level& level, const Body& looker, const Body& seen);

}  // namespace ge::gen1
