// What a program asks one game's servers, held as one value in the game's network row
// (`NetModule::asks`, net/net_module.hpp): the status and master queries the server browser sends,
// the forwarders' lists, the LAN ports and the master's port, the remote console's packet and its
// answer, and the masters an install names. The window's JOIN A GAME page (net/game_browse.cpp),
// the player's CLI (cli/spec.cpp) and the hub (hub/main.cpp) read it off the row of the game they
// serve, so none of them names a game's protocol; a hook left null is a thing the game has none of.
//
// ge:summary What a program asks one game's servers: queries, routes, LAN and master ports, rcon,
// ge:summary an install's masters
// ge:keywords server-asks net-module module-table server-query route-query lan-ports master-port
// ge:keywords rcon install-masters shipped server-browser game-filter
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hops/forward/routes.hpp"
#include "net/server_list.hpp"
#include "net/shared_servers.hpp"
#include "serverlist/game_filter.hpp"

namespace shooters_edge::net {

// Whether an answer a game's reader takes is of that game, where another game's servers answer in
// the same form: `maybe` when nothing in it says.
enum class Plays : uint8_t { no, maybe, yes };

struct ServerAsks {
  ge::net::ServerQuery (*query)() = nullptr;      // its servers' status and masters' lists
  ge::forward::RouteQuery (*routes)() = nullptr;  // its forwarders' lists (null: none)
  uint16_t lan_first = 0, lan_last = 0;           // the ports a LAN scan asks
  uint16_t master_port = 0;                       // a master's port when its address names none
  // The remote console: a command packed with its password into `out` (its size, 0: no room),
  // and the text of an answer (false: not one).
  size_t (*rcon)(std::string_view password, std::string_view command, uint8_t* out,
                 size_t cap) = nullptr;
  bool (*read_rcon)(const uint8_t* data, size_t size, std::string& text) = nullptr;
  // The game's own filters on JOIN A GAME, on words its servers answer with (null: none). A setting
  // one names is the game's to register.
  std::vector<ge::serverlist::GameFilter> (*filters)() = nullptr;
  // A name its servers say, as plain text (null: the classic letters, classic/glyph_caption.hpp).
  std::string (*plain)(std::string_view text) = nullptr;
  // Whether a server's match can be watched by joining it, as its answer says (null: it cannot).
  bool (*watchable)(const ge::net::ServerInfo& info) = nullptr;
  // Whether an answer its query reads is one of its own servers' (null: it may be). A join asks
  // every game (net/join_game.hpp), so a game whose answers another's servers share tells them
  // apart.
  Plays (*plays)(const ge::net::ServerInfo& info) = nullptr;
  // Its servers at this port answer no status question and are known by the port alone (0: none).
  uint16_t silent_port = 0;
  // The masters an install's own files name (empty: none).
  std::vector<std::string> (*install_masters)(const std::string& basedir) = nullptr;
  // The masters the game ships, asked on a fresh install (net/shared_masters.hpp joins every
  // built game's; empty: none).
  std::span<const ge::net::ShippedServer> shipped;
};

// The remote console of the classic games: one packet for all of them, `rcon <password> <command>`
// out of band (the password quoted when it holds a space).
size_t pack_rcon(std::string_view password, std::string_view command, uint8_t* out, size_t cap);
// The answer of Quake II's and Quake III Arena's servers: `print`, a line's end, the text.
bool read_print_packet(const uint8_t* data, size_t size, std::string& text);

}  // namespace shooters_edge::net
