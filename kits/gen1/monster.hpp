// HOW A MONSTER THINKS. It stands and looks; it wakes at a player it sees or a noise its room
// heard; then it walks after its target in one of eight ways, a step a state, and asks at each step
// whether to strike or shoot. All of it hangs on its run of states (cast.hpp): `look` is the action
// of the standing ones, `chase` of the walking ones, and its attack's states face the target and do
// the game's harm.
//
// It does not know the way: it goes toward its target, and where that fails it tries the others. A
// line that opens lets it "step" without moving. What it will not do is turn right back, until
// nothing else is left.
//
// The order of every test and draw here is the generation's own, and its slips are kept: one that
// is hemmed in all round does not shoot, and some first looks see nobody.
//
// ge:summary A monster's looking, waking, chasing, choosing a way, and choosing to strike or shoot
// ge:keywords monster ai think look wake chase walk way direction melee missile-range attack target
// ge:keywords face_target near_enough wants_to_shoot look_for_players new_way take_step
// ge:skill gen1 bots
// ge:test tests/gen1_monster_test.cpp
#pragma once

#include "gen1/cast.hpp"

namespace ge::gen1 {

// The actions of its states.
void look(Cast& cast, Body& body);
void chase(Cast& cast, Body& body);
// Turns to its target, and ends its ambush; at one half unseen the aim strays.
void face_target(Cast& cast, Body& body);

// A player it sees becomes its target. Ahead is half the world, and all round when he is near.
bool look_for_players(Cast& cast, Body& body, bool all_round);

bool near_enough(Cast& cast, const Body& body);  // to strike its target
bool wants_to_shoot(Cast& cast, Body& body);     // at its target
bool take_step(Cast& cast, Body& body);          // along its way, or a line it opened
void new_way(Cast& cast, Body& body);            // toward its target, and the first step of it

}  // namespace ge::gen1
