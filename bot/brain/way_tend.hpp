// Looking after himself on the way through a map (way_through.hpp): between fights he takes the
// health, the armour, the guns and the ammunition lying about before he walks on.
//
// ge:summary The way through's breather: health, armour, guns and ammunition fetched between fights
// ge:keywords way_tend breather heal between-fights campaign mortal health armour pickup recover
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_tend_test.cpp
#pragma once

#include <functional>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

// How long a walk (s) the item is worth to him now; 0 when it is worth none. A health box is worth
// a long way back to a man nearly dead and a few steps to one scratched; a gun he lacks and armour
// better than his a short detour; ammunition only while he is short of it.
double way_tend_worth(const ItemSpot& it, const Stats& now);

// With nobody about (`FightMode::roam`): the item he goes for before the map's way (its node; -1
// none), the one whose walk is the smallest part of what it is worth. The one he is on its way to
// is kept while it lies there and is still worth its walk. Given up on as `way_arm`'s are.
int32_t way_tend(WayThrough& w, const Fighter& f, const BotView& s, const Stats& now, double t,
                 const std::function<bool(int32_t)>& reach);

// He sets out for the item `ent` once more: false when he has done so too often without ever coming
// to it (e4m8's box behind monsters: to it and back for two minutes, each sight of them a turn).
bool way_tend_start(WayThrough& w, int ent);

// His speed upward at a plan: falling hard with an item gone to a moment ago, he fell off the way
// there. Counted once a fall, and the item left for good at the second.
void way_tend_fall(WayThrough& w, float up_speed, double t);

}  // namespace ge::shooterbots
