// BACK THE WAY HE CAME (campaigns): hurt with monsters at him, or shot at by several, he steps back
// along his own way to the nearest place they do not see, and takes them there as they follow, one
// at a time. That is how a person plays a room too hot for him: what lies behind is cleared and
// known. Before it he danced in the open before all of them until he died (e1m3's first hall).
//
// ge:summary Stepping back along his own way out of the monsters' sight, to take them as they come
// ge:keywords way_fall_back fallback retreat trail breadcrumbs corner out-of-sight campaign mortal
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_fallback_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

// The place on his way here to step back to: the last of `trail` that none of `foes` (their eyes)
// has a clear line to and `cost` (s, from where he is; huge for no way) is a short walk to. -1
// none.
int32_t fall_back_place(const NavGraph& g, const BotView& s, std::span<const int32_t> trail,
                        ge::shooter::Vec3f self, std::span<const ge::shooter::Vec3f> foes,
                        const std::function<double(int32_t)>& cost);

// Every command, before the plan: true while he steps back or waits there (`Fighter::objective` is
// the place then, and the plan's own way stands still).
bool way_fall_back(WayThrough& w, Fighter& f, const MapNav& nav, const BotView& s, int me,
                   double t);

}  // namespace ge::shooterbots
