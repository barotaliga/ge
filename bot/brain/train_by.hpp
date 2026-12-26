// A train that goes to and fro across his way is let by: he steps out of its track, waits until it
// has left the place he is bound for, and goes in behind it.
//
// Following it up his way he meets its face at the end of its track, and as it comes back it shoves
// him the whole way with it: hangar2's sewer, the stairs out of it beside the last stop of a slab
// that fills the passage, seventeen minutes of the round. A person sees it once and stands aside.
//
// ge:summary Stepping out of a train's track and going in behind it
// ge:keywords train_by train func_train to-and-fro shoved track step-aside let-by moving-platform
// ge:skill shooterbots bots
// ge:test tests/shooterbots_train_by_test.cpp
#pragma once

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

// One he rides that never waits, stopped under him (his head under an edge: fact2's lift, carried
// past the floor, stood under the top of its shaft with him for the rest of the map): he goes to
// where there is room over it, and it goes on.
//
// The step aside and the wait there on `cmd` (its axes alone); true when the keys are taken. In a
// campaign only.
bool train_by(Fighter& f, const BotView& s, int me, double t, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
