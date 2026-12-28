// THE MAPS A PLAYER'S OWN TEXTURES CAME WITHOUT, MADE BESIDE THE GAME
// (classicenhance/own_maps.hpp): a map's read lays those already made and leaves the rest here;
// they are made on threads that give way to the game, the walls drawn with what they have
// meanwhile, and once all are done the window reads the world again (`own_maps_made`). A build
// without classic enhance makes none.
//
// One job a program: a map read while it runs adds its textures to it. A texture is made once in a
// run, so one whose file cannot be written is not begun again at every read.
//
// ge:summary Makes the missing bumps of a player's own textures beside the game, then says so
// ge:keywords own-textures own-maps background job reload normal-map replacement-texture
// ge:keywords lay_own_maps own_maps_made own_maps_at_once
// ge:skill classicenhance shooter
// ge:test tests/shooters_edge_classicenhance_own_maps_test.cpp
#pragma once

#include <span>

#include "brush/pictures.hpp"

namespace shooters_edge::client {

// The maps made for the player's own among `pictures`, laid; those not made yet begun.
void lay_own_maps(std::span<ge::brush::MapPicture> pictures);
// Whether maps were made since it was last asked, with none left to make: the world drawn is to be
// read again.
bool own_maps_made();
// Whether a read makes what is missing itself and waits (a lab's pictures, a test's): off unless
// set.
void own_maps_at_once(bool on);

}  // namespace shooters_edge::client
