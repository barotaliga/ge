// WHAT THE PLAYERS OF A MATCH SAY TO EACH OTHER in Return to Castle Wolfenstein's multiplayer:
//
// - `say` to everyone, `say_team` to the speaker's own side with the place it stands near,
//   `say_limbo` to everyone from the menu of those who wait, `tell <number>` to one player (and
//   back to the speaker), and `gc <number> <order>`, one of seven ready orders told the same way.
//   A line is at most 149 letters. Watchers are heard by watchers alone.
// - `vsay` and `vsay_team` call out one of the ready voice lines by its name: each client plays it
//   in the speaker's voice and shows where it was called from. A player who calls too often is
//   told so and not heard until it has been quiet for a while (`g_voiceChatsAllowed`, 0: nobody
//   calls anything).
//
// All but the orders work while the end of a round is shown. The server's own log keeps what is
// said to more than one player (`RtcwRulesSettings::keeps_talk`).
//
// ge:summary Return to Castle Wolfenstein's chat in a match: all, side, one player, voice lines
// ge:keywords rtcw match chat say say_team say_limbo tell vsay vsay_team voice-chat spam gc orders
// ge:skill shooter
// ge:test tests/rtcw_match_talk_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"

namespace shooters_edge::server {

// False when `words` are none of the above.
bool rtcw_match_talk_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words);

}  // namespace shooters_edge::server
