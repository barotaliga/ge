// THE WAY A SHOOTER LOOKS, as three unit vectors in a host's own vector type: what a classic game's
// shared shots (games/q1/defs/q1_shots.hpp, games/q2/defs/q2_shots.hpp) are handed, since a rules
// package links no sine to turn angles into them itself.
//
// ge:summary The axes a shot is aimed along, in the vector type of the rules that fire it
// ge:keywords shot-axes aim forward right up one-path host remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q1_shots_test.cpp
#pragma once

namespace ge::classic {

template <class Vec>
struct ShotAxes {
  Vec forward, right, up;
};

}  // namespace ge::classic
