// THE CHEATS a player types in Return to Castle Wolfenstein, where the server lets
// them (`RtcwRulesSettings::cheats`) and the player lives:
//
// - `god` (nothing takes health), `notarget` (no one sees or hears the player), `noclip` (flight
//   through walls), `nofatigue` (the legs never tire): each on or off, and says which.
// - `give all|health|weapons|holdable|ammo|allammo|armor|keys`, with an amount after health, ammo
//   (then the weapon in hand's alone), allammo and armor; or an item by its name on the screen.
// - `setviewpos x y z yaw`: the player stood there; `entitycount`: the level's things and its dead
//   on the host's console. Neither asks whether the player lives.
//
// `kill` ends the player's life and `where` tells his place; neither needs leave.
//
// In a match they are the same, but for `give`: the guns are multiplayer's, rounds come by the
// thousand, armour is not to be had, and an item is one of the match's. `kill` is the match's own
// (rtcw_match.hpp), and a new body has none of the marks. `levelshot` asks for a kind of game no
// match is.
//
// ge:summary Return to Castle Wolfenstein's cheats: god, notarget, noclip, nofatigue, give, kill
// ge:keywords rtcw cheat cheats god notarget noclip nofatigue give kill client-command
// ge:keywords where setviewpos entitycount
// ge:skill shooter
// ge:test tests/rtcw_game_cheats_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace shooters_edge::server {

struct RtcwGameRules;

// The words the client in `slot` typed; false when they are none of the above.
bool rtcw_cheat_typed(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words);

}  // namespace shooters_edge::server
