// ANOTHER GAME'S WEAPONS FIRED (rtcw_worn_arms.hpp): what leaves a player's gun while the server
// has them on, in the campaign and in a match.
//
// Each shot is fired by its own game's code, the same that fires it at home, over this world
// (rtcw_worn_shot.hpp).
//
// - **A cut** reaches one body or breakable at arm's length, a stab's marks told.
// - **Lines** strike at once. What the lines of one shot do to a body is one blow, as in those
//   games. They stop at a wall, go on through what they break and, a rail's, through bodies. In a
//   match they meet the others where the shooter saw them, by the server's own setting.
// - **What is sent** flies as this game's missiles do (rtcw_game_missiles.hpp).
// - No blow finds a head, a campaign character's shield turns lines away all the same, and
//   whoever dies was killed by the weapon in the hands.
//
// ge:summary The shots of Quake's, Quake II's and Quake III Arena's weapons in this game's rules
// ge:keywords rtcw classic-remix sv_wear worn-shots pellets rail beam discharge rtcw_worn_fire
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::server {

struct RtcwGameRules;

// The shot `slot` just let go, as another game's; false: it fires its weapon as itself. `shots`:
// the rounds of this step of a held fire run (the shot event's word), 0 for a whole shot. One that
// waits after its press (`RtcwWornArm::waits_ms`) is left on its way.
bool rtcw_worn_fire(RtcwGameRules& r, int32_t slot, int32_t shots = 0);
// Once a frame: what was on its way strikes or leaves when its wait is over, along the view as it
// is by then. It never does if who pressed it has died or changed weapon.
void rtcw_worn_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
