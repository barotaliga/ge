// A dead body in a machine's way: a train a campaign's button sends round stands still short of its
// stop with a body against it (ware1's crate, a berserk killed on its track lies between it and the
// wall, and the door it opens on its way never opens again). He shoots the body to pieces, as a
// player does, and the machine goes on.
//
// ge:summary A train jammed by a dead body: found, looked at and shot apart
// ge:keywords jam jammed-train corpse gib ware1 find_jam shoot_jam crate func_train
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_through_test.cpp
#pragma once

#include "bot/brain/fighter.hpp"
#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

// The trains of `w.passing` watched at `t`: each noted while it moves, and the body one stands
// still against off its stops into `f.jam_body` (-1: none). Called with every plan.
void find_jam(WayThrough& w, Fighter& f, const ge::shooterbots::BotView& s, int me, double t);

// The view and the trigger on `f.jam_body`, with no enemy to fire at. True when it fires.
bool shoot_jam(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, sh::MoveCmd& cmd);

}  // namespace ge::shooterbots
