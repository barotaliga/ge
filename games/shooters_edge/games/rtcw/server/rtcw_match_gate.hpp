// WHO IS LET INTO A MULTIPLAYER MATCH of Return to Castle Wolfenstein, and who is sent away:
//
// - **Addresses.** The operator's list is one text, `10.0.0.* 192.168.1.7`: up to four numbers an
//   entry, `*` or a number left out standing for any. Whoever is on it stays out, or, with
//   `bans_shut_out` off, only whoever is on it comes in. `addip`, `removeip` and `listip` change
//   and show it. The server's own machine is always let in.
// - **The password**, asked of everyone but bots and the server's own machine; "none" is no
//   password.
// - **Lives.** Where they are counted, one who has played this round and left it is not let in
//   again until the next: a new connection would be a new set of lives. Players are told apart by
//   the id their client sends, and one that sends none is let in. `listmaxlivesip` lists them.
// - **The idle.** One of a side who touches nothing for as long as the operator allows is warned
//   ten seconds before the end of it, and then removed.
// - **The operator's hand.** `forceteam <player> <side>` moves a player as if they had asked to,
//   and `entitylist` lists what is in the level.
//
// ge:summary Who may join a Return to Castle Wolfenstein match: bans, password, lives, the idle
// ge:keywords rtcw match ban addip removeip listip listmaxlivesip address-mask password refused
// ge:keywords enforce-max-lives inactivity idle-drop forceteam entitylist
// ge:skill shooter net
// ge:test tests/rtcw_match_gate_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
struct RtcwGameRules;
struct RtcwRulesSettings;

// Why whoever comes from `address` ("10.0.0.7:27960"; empty: this machine) with the user info
// `info` is not let in; empty when it is. `first` is a new connection, not a level's restart.
std::string rtcw_match_refusal(const RtcwGameRules& r, std::string_view address,
                               std::string_view info, bool first);

bool rtcw_match_asks_password(const RtcwRulesSettings& set);

// `slot` plays: with its lives counted, its id is kept until the round is over.
void rtcw_match_counted_in(RtcwGameRules& r, int slot);

// `slot` sent `cmd`: false once it has been idle too long, and is dropped.
bool rtcw_match_awake(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd);

// A line of the server's console: addip, removeip, listip, listmaxlivesip, forceteam, entitylist.
// False when it is another.
bool rtcw_match_gate_ordered(RtcwGameRules& r, const std::vector<std::string_view>& words);

}  // namespace shooters_edge::server
