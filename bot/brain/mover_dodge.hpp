// Out of the way of what crushes: a train, a crusher or a heavy door coming at him is stepped clear
// of before it arrives, as a person does who sees it move.
//
// A MOVER THAT HURTS (`NavMover::dmg`, a map's own word) is carried on along its course for
// kAhead_s against the keys he presses. Where the two meet he takes the heading, of the eight his
// keys make under the view he has, that it does not meet: the one nearest his wish; with none, the
// one it meets last. One that comes along the floor at him in its lane is seen from farther off,
// and left by two legs: up the hall ahead of it and out by the passage at the side. A mover he
// stands on, or one that comes up under his feet, carries him instead. A lever that tips over
// beside him is left the same way: out from under where it comes down.
//
// ge:summary Stepping clear of a train or a crusher that comes at him
// ge:keywords mover-dodge moverdodge crusher train func_train squash step-aside
// ge:skill shooterbots bots
// ge:test tests/shooterbots_mover_dodge_test.cpp
#pragma once

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

// The step clear on `cmd` (its axes alone); true when the keys are taken.
bool mover_dodge(Fighter& f, const BotView& s, int me, double t, ge::shooter::MoveCmd& cmd);

// One that came down in front of him and stands there: the plate he stands on calls it down for as
// long as he is on it (e4m2's crusher door, pushed at for half a minute). He backs off it, watches
// it rise and runs on under it. True when the keys are taken.
bool crusher_back(Fighter& f, const BotView& s, int me, double t, ge::shooter::MoveCmd& cmd);
// A train that cannot go on because he stands before it, its floor a step up from his: he steps
// onto it. In mine4's shaft a companion waited on the track for the car his leader came on, and
// the whole line of cars stood still to the end of the map. In a campaign only.
bool car_boarded(Fighter& f, const BotView& s, int me, double t, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
