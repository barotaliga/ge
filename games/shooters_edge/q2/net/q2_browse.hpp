// QUAKE II'S STATUS QUERY AND MASTERS, as the engine's server list reads them
// (net/server_list.hpp): `q2_query()` is the four functions JOIN A GAME hands it while Quake II is
// the game loaded, so the browser lists our Quake II servers and the ones already running on the
// internet, whichever program serves them, and the matches the rendezvous lists.
//
// - THE STATUS QUERY is a connectionless `status\n`. The reply is `\xff\xff\xff\xff` `print\n`,
//   the server info as `\key\value` pairs on one line, then one line a player: `frags ping
//   "name"`.
// - THE INFO READ into the engine's words: `hostname` the name, `mapname` the map, `maxclients`
//   and `maxspectators` (ours) the slots, `gamedir` or `game` the game ("baseq2" read as the base
//   game, ""), `needpass` bit 1 a password. The MODE is `coop` when `coop` is set, `team` when
//   `deathmatch` is and `dmflags` sets teams by skin (64) or by model (128), `ffa` when
//   `deathmatch` alone is, `single` when neither.
// - THE MASTER QUERY is `query\n` and a zero byte (no header); the reply is `\xff\xff\xff\xff`
//   `servers ` then six bytes a server, its IPv4 address and port in network order.
//
// ge:summary Quake II's status query and master list for the engine's server list
// ge:keywords q2 status-query master-server server-browser serverinfo hostname mapname
// ge:keywords maxclients needpass dmflags coop deathmatch players q2_query lan-ports
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_browse_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "net/server_list.hpp"

namespace shooters_edge::net {

// The ports a LAN's Quake II servers are looked for on, and the port a master listens on when
// its address names none.
inline constexpr uint16_t kQ2LanFirstPort = 27910, kQ2LanLastPort = 27915;
inline constexpr uint16_t kQ2MasterPort = 27900;

size_t q2_status_query(uint8_t* out, size_t cap);
bool q2_read_status(const uint8_t* data, size_t size, ge::net::ServerInfo& out);
size_t q2_master_query(uint8_t* out, size_t cap);
bool q2_read_master(const uint8_t* data, size_t size, std::vector<ge::net::Address>& out);

// The four together, our servers' id at the engine's masters and Quake II's at the rendezvous.
ge::net::ServerQuery q2_query();

}  // namespace shooters_edge::net
