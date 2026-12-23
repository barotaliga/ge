// The fight against a monster whose bolt cannot be stepped out of (a shambler's lightning): it
// raises its arms first, so he fights from beside a corner and is behind it when the bolt comes.
//
// - **The post**: in its sight he stays where a step or two takes him behind something, and does
//   not walk out into the open to it; with nothing near, he goes to the nearest place that has.
// - **The duck**: as its arms go up, seen for a reaction's time, he steps to the nearest place its
//   line does not reach and waits there until the bolt is over.
//
// Near enough for its claws the steps off it have the feet (`BotArsenal::keep_off`), but for the
// duck.
//
// ge:summary Peeking at a shambler from a corner, and ducking behind it while its lightning strikes
// ge:keywords foe_cover shambler lightning pillar corner duck cover peek wind-up hide monster
// ge:skill shooterbots bots
// ge:test tests/bot_foe_cover_test.cpp
#pragma once

#include "bot/brain/fighter.hpp"

namespace ge::shooterbots {

// Whether the line from a bolt's start `from` misses a player standing at `at`, both shoulders.
bool out_of_line(const ge::shooter::Server& sv, ge::shooter::Vec3f from, ge::shooter::Vec3f at);

// The keys of the duck or the post; false (and `cmd` untouched) when the monster in his sights, or
// the one he hides from, throws no bolt or there is nothing to stand behind.
bool foe_cover(Fighter& f, const BotView& s, int me, float yaw, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
