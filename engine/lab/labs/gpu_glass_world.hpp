// THE WINDOWS LAB'S OWN ROOMS: two rooms with a wall between, the wall holding an etched slab and a
// broken one, a leaded window painted on a side wall, and three lamps.
//
// ge:summary The windows lab's rooms: an etched slab, a broken slab and a leaded picture of a window
// ge:keywords lab glass window built-in-room etched broken leaded windowed_rooms
// ge:skill render labs
#pragma once

#include "relight_scene.hpp"

namespace ge::lab::glass_stage {

relight_scene::World windowed_rooms();
// Somebody 1.8 m tall made of balls, their feet at (0, 0, 0), looking along +z.
relight_scene::World stand_in();
// `figure` turned about the upright by `turn` and set down at (x, y, z).
void set_down(relight_scene::World& figure, double x, double y, double z, double turn);

}  // namespace ge::lab::glass_stage
