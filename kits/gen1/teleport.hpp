// CARRIED AWAY: the mark a teleport line leads to, and a body put down somewhere else at once. Who
// may go, the fog and the sound are the game's.
//
// The place is asked in a way of its own: only bodies that can be shot stand in the way, whatever
// their height, and walls are not asked. So a body may end up over an edge, on the floor of the
// room its middle is in.
//
// ge:summary The mark a teleport line leads to, and a body put down at another place
// ge:keywords teleport telefrag mark destination teleport_goal put_down tele
// ge:skill gen1
// ge:test tests/gen1_lines_test.cpp
#pragma once

#include "gen1/play.hpp"

namespace ge::gen1 {

// The first body of `kind`, in the order they were made, in the first room with the tag that has
// one.
int teleport_goal(const Play& play, int tag, int kind);

// Puts the body at (x, y) on the floor there, and forgets the lines its step still had to cross.
// `meets(game, play, body, other)` is called for everyone in the way, and false refuses the place.
bool put_down(Play& play, Body& body, Fixed x, Fixed y,
              bool (*meets)(void* game, Play& play, Body& body, Body& other), void* game);

}  // namespace ge::gen1
