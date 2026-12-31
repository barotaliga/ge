// WHAT MOVES A CHARACTER'S BODY ONCE IT IS DEAD, in Return to Castle Wolfenstein's single player:
// between its moves its speed is given a push here, and the move carries it along.
//
//   move_body(...);                    // a dead character's move, with no command
//   rtcw_corpse_pushed(rules, slot);   // its speed for the next
//
// - **A slippery floor** (stairs mostly: a surface the map marks as slippery to the dead, with the
//   way down as compass bits) adds 32 units a second that way each move. A body whose head is in
//   the wall stays where it is from then on.
// - **Out of the walls.** For five seconds after its death a body near the player whose head lies
//   behind something solid, as seen from its middle, is driven 80 units a second toward its feet,
//   never faster than 100 and never against the way it goes; nor does it slide on stairs after.
// - Both go by where its head is (rtcw_body_joints.hpp): a body whose joints are not known lies.
//
// ge:summary Return to Castle Wolfenstein's dead characters pushed: down slippery stairs, out of
// ge:summary walls
// ge:keywords rtcw corpse dead body push slide slippery monster-slick stairs head wall
// ge:keywords rtcw_corpse_pushed
// ge:skill shooter
// ge:test tests/rtcw_body_joints_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

void rtcw_corpse_pushed(RtcwGameRules& r, int32_t slot);

}  // namespace shooters_edge::server
