// The steps a person fights a monster's own attack with (BotArsenal::dance).
//
// - **In and out** (an ogre, the knights): walked up to until it saws or swings, then backed off
//   out of its reach, firing all the while, and in again. Near it an ogre never throws; from a
//   distance its grenades are the danger.
// - **The leap** (a fiend): in the air it cannot turn, so the side key alone, held one way until it
//   is down.
//
// - **Off its head**: dropped onto one from above, he walks off it, away from its middle, and
//   turns on it from the floor. The way on leads down through it, and he circled on top, shot from
//   below.
//
// Not with a launcher in hand (his own blast), nor up or down a step too high to walk.
//
// ge:summary The feet against an ogre, a knight and a fiend: in, out, off its leap and its head
// ge:keywords foe_dance off_its_head monster ogre knight fiend chainsaw leap
// ge:keywords in-and-out walk-up sidestep
// ge:skill shooterbots bots
// ge:test tests/bot_foe_dance_test.cpp
#pragma once

#include "bot/brain/fighter.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace ge::shooterbots {

// Which way he goes now: `in` was his last, `dist` where the two will be a moment from now.
bool dance_in(const FoeDance& d, bool in, float dist);

// The keys against the monster in `f`'s sights; false (and `cmd` untouched) when it has no dance or
// there is no room for the step.
bool foe_dance(Fighter& f, const BotView& s, int me, float yaw, bool blast,
               ge::shooter::MoveCmd& cmd);

// The keys off the head of the monster in `f`'s sights when he stands on it; false (and `cmd`
// untouched) when he stands elsewhere.
bool off_its_head(const Fighter& f, const BotView& s, int me, float yaw, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
