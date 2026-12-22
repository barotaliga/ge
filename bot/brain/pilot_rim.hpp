// THE MIDDLE OF A THIN FLOOR (`thinfloor`): the way's nodes stand on a grid, wherever it falls on a
// floor, and on a rim or a beam over lava or slime that is as often its lip as its middle: a key
// held a moment too long there is over the side. A person walks the middle.
//
// ge:summary The pilot's aim on a floor beside lava or slime moved off its lip, to its middle
// ge:keywords pilot rim beam ledge lip middle centre thin-floor thinfloor lava slime mid_floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#pragma once

#include "bot/brain/pilot.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots::pilot_parts {

// `aim`, walked at from `from`, moved across the way: with the pit on both sides within reach, to
// the middle between them; with it on one, off that lip by a player's width. As it is where no pit
// is near, or the floor beside it is wide.
Vec3f mid_floor(const Pilot& p, const MoveWorld& world, Vec3f from, Vec3f aim);

// THE LEDGE KEPT (`ledgestop`): on foot at `at` with a way that keeps its height, how far under him
// a floor is a fall off that way, units; 0 where no way is walked, or a jump is on its run.
float kept_ledge(const Pilot& p, Vec3f at);

}  // namespace ge::shooterbots::pilot_parts
