// QUAKE III ARENA'S SERVERS IN THE SERVER LIST: the four functions the engine's server list
// (net/server_list.hpp) asks a game for, so the window's browser lists this game's servers,
// ours and every other program's.
//
// - THE STATUS ASK is the connectionless `getstatus`; the answer (q3_browse.hpp) is read into
//   the engine's words: `sv_hostname` the name, `mapname`, `sv_maxclients` the seats, `game` the
//   mod folder ("" for the base game), `g_needpass` a password, `g_gametype` the mode (0 `ffa`,
//   1 `duel`, 2 `single`, 3 `team`, 4 `ctf`). A player's line gives score, ping and name.
// - THE MASTER ASK is `getservers 68 empty full` (the protocol, and servers with nobody in or
//   no seat left wanted too); the answer is `getserversResponse` and then, each after a `\`,
//   six bytes a server: its IPv4 address and its port, high byte first. `\EOT` ends a list; a
//   master with many servers sends several answers.
//
// ge:summary Quake III Arena's status and master asks for the engine's server list
// ge:keywords q3 server-list server-browser getstatus getservers master q3_query lan-ports mode
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_browse_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "net/server_list.hpp"

namespace shooters_edge::net {

// The ports a LAN's servers are looked for on.
inline constexpr uint16_t kQ3LanFirstPort = 27960, kQ3LanLastPort = 27963;

size_t q3_status_query(uint8_t* out, size_t cap);
bool q3_read_status(const uint8_t* data, size_t size, ge::net::ServerInfo& out);
size_t q3_master_query(uint8_t* out, size_t cap);
bool q3_read_master(const uint8_t* data, size_t size, std::vector<ge::net::Address>& out);

// The four together, with our servers' id at the engine's masters and the game's at the
// rendezvous.
ge::net::ServerQuery q3_query();

}  // namespace shooters_edge::net
