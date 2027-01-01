// HOW SOMEBODY DIES in a film (`knox dies limp from rook force 500 up 30`): in an animation of its
// figure, as a limp body or blown to pieces, thrown as hard and the way the line says. Worked out
// once into the timeline (plan.hpp's `Death`), with the flight a camera follows; the game draws the
// limp body and the pieces, which only it can.
//
// ge:summary A film's deaths put on its timeline: the kind, the push and the flight to the floor
// ge:keywords movie death dies limp gibbed gibs ragdoll force push thrown corpse
// ge:skill movie
// ge:test tests/movie_deaths_test.cpp
#pragma once

#include <string>

#include "movie/plan.hpp"

namespace ge::movie {

// Thrown along `yaw`. Returns when it is over; `wrong` says what the figure cannot do and what it
// does in its place.
double die(Plan& plan, ActorTrack& a, const Direction& d, double t, double yaw, std::string& wrong);

}  // namespace ge::movie
