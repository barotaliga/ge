// JOIN A GAME in the loaded game's words: the server list's queries, LAN ports, masters' port and
// forwarders handed to the page (menu/servers_page.hpp) for the game a window has loaded, at its
// start and again whenever another game is loaded. Each comes off the game's network row
// (`NetModule::asks`, net/server_asks.hpp); a game with no row takes the home game's (the first
// SE_GAMES names), and the masters an install names are the home game's reading of it.
//
// - Quake II (`q2`): its status and master queries (games/q2/net/q2_browse.hpp), the LAN broadcast
// to
//   ports 27910 to 27915, a master's port 27900, no forwarders.
// - Quake III Arena (`q3`): its status and master asks (games/q3/net/q3_list.hpp), the LAN
// broadcast
//   to ports 27960 to 27963, a master's port 27950, no forwarders.
// - Quake and QuakeWorld (`q1`, the home game in a full build): QuakeWorld's queries
// (games/q1/net/qw_browse.hpp), ports 27500 to 27505, a master's
//   port 27000, and the forwarders `sb_findroutes` asks.
//
// ge:summary JOIN A GAME set to the loaded game's queries, LAN ports, masters' port and routes
// ge:keywords server-browser join-a-game browse_for browse_game q2 q3 qw lan-ports master-port
// ge:skill net ui
// ge:test tests/shooters_edge_q2_browse_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "serverlist/server_browser.hpp"

namespace shooters_edge::menu {
class ServersPage;
}

namespace shooters_edge::net {

// The game's own half of a server browser page: its protocol and ports, filters, words, what a join
// takes (`setting` reads one of the player's by name) and how a match is watched. For the window's
// page and for `secli servers find`, which shows the same servers the same way.
void browse_game(ge::serverlist::BrowserGame& game, std::string_view game_id,
                 std::function<std::string(std::string_view)> setting);

// With `basedir`, the masters that install lists too (`BrowserGame::masters`); without, they are
// kept.
void browse_for(menu::ServersPage& page, std::string_view game_id,
                const std::string* basedir = nullptr);

}  // namespace shooters_edge::net
