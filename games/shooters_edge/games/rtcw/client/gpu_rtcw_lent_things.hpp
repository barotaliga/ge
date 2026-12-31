// THIS GAME'S THINGS LENT TO ANOTHER GAME'S RULES (`cr_items rtcw`), as its row in the world's
// effects hands them over (client/effects/world_fx.hpp's `lends`, `lend_things`, `lent_fire`).
//
// The weapon in the player's hand is drawn by this game's own drawer (gpu_rtcw_held_things.hpp):
// the hands' clips, the parts that move with them, the barrels that turn, the flash at the muzzle.
// So is what lies on a map: still, in its own materials, never quite dark and brighter while it is
// looked at. What flies is a model on the rules' own place, which the window draws from their list.
//
// ge:summary The window's drawer of this game's held weapons under another game's rules
// ge:keywords rtcw classic-remix cr_items lend_things rtcw_lends lent-hand muzzle-flash draws_hand
// ge:skill render classic
// ge:test tests/rtcw_lent_hand_test.cpp
#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {

// Whether a list of models names a weapon of this game's.
bool rtcw_lends(std::span<const std::string> models);
std::unique_ptr<WorldThings> make_rtcw_lent_things(const ThingsRead& read);
LentFire rtcw_lent_fire(std::string_view model);

}  // namespace shooters_edge::client
