// THE MASTERS SHIPPED WITH THE GAME: who JOIN A GAME, the hub and the CLI ask for Return to Castle
// Wolfenstein's multiplayer servers before the player has named any (net/shared_servers.hpp). They
// are only asked, never told of a server; a file in the player's `servers/masters` folder with the
// same address switches one off or moves it.
//
// ge:summary The masters shipped with Return to Castle Wolfenstein, asked for its servers
// ge:keywords rtcw master masters shipped-masters default-masters server-list rtcw_masters
// ge:skill net shooter
// ge:test tests/rtcw_list_test.cpp
#pragma once

#include "net/shared_servers.hpp"

namespace ge::classic {

inline constexpr net::ShippedServer kRtcwMasters[] = {
    {.name = "wolfmaster", .address = "wolfmaster.idsoftware.com:27950", .game = "rtcw"},
    {.name = "dpmaster-wolfenstein", .address = "dpmaster.deathmask.net:27950", .game = "rtcw"},
};

}  // namespace ge::classic
