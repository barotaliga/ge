// QUAKE III ARENA'S SERVERS IN THE SERVER LIST: what the kit's asks (gen3/server_list.hpp) need
// of this game, so the window's browser lists its servers, ours and every other program's: the
// protocol its master files them under, its game types' names, its base folder, its LAN ports.
//
// ge:summary Quake III Arena's status and master asks for the engine's server list
// ge:keywords q3 server-list server-browser getstatus getservers master q3_query lan-ports mode
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_browse_test.cpp
#pragma once

#include <cstdint>

#include "net/server_list.hpp"

namespace shooters_edge::net {

// The ports a LAN's servers are looked for on.
inline constexpr uint16_t kQ3LanFirstPort = 27960, kQ3LanLastPort = 27963;

// The asks and their readers, with our servers' id at the engine's masters and the game's at the
// rendezvous.
ge::net::ServerQuery q3_query();

}  // namespace shooters_edge::net
