// CAPTURE THE FLAG'S BASES OFF A MAP: the two flags' places as the map's entities stand them, by
// the class names the first and second generation's capture the flag maps share
// (`item_flag_team1` red, `item_flag_team2` blue), so a game's module that reads such maps has its
// bases in one call.
//
// ge:summary Capture the flag's two bases off a map's entities (item_flag_team1, item_flag_team2)
// ge:keywords ctf capture-the-flag item_flag_team1 item_flag_team2 flag-base ctf_bases
// ge:skill bots
// ge:test tests/bot_ctf_test.cpp
#pragma once

#include <array>

#include "brush/map.hpp"
#include "shooter/vec.hpp"

namespace ge::shooterbots {

// The two bases, red's then blue's; false when either is missing (not a capture the flag map).
bool ctf_bases(const ge::brush::Map& map, std::array<ge::shooter::Vec3f, 2>& out);

}  // namespace ge::shooterbots
