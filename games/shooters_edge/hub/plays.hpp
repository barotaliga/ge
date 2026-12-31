// THE HUB'S GAMES, one row each (`ge::hub::HubSpec::plays`), made from the game modules built in
// (net/net_module.hpp): every game whose servers a program can ask has one, so a game added to
// SE_GAMES is on the hub with no line written here. A row asks its servers in the game's own
// protocol and marks each answer as that game's (`*game`), takes its masters from the shared
// folder's and its own install's, and its maps from its own files (hub/installs.hpp).
//
// WHAT A MATCH ON A MAP DRAWS FROM (`map_files`): a game with a listen server is run on it and its
// lists read (client/content/play_content.hpp); one with none names the page's basics, the figures
// its players may wear and what the map's own entities name (client/content/play_content.hpp's
// `watch_files`).
//
// ge:summary The hub's row for every game built in: its servers, masters, files and maps
// ge:keywords hub plays hub-game hub_plays per-game browse masters map_files games-on-the-hub
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "hub/spec.hpp"
#include "net/server_list.hpp"

namespace shooters_edge::hub {

std::vector<ge::hub::HubGame> hub_plays();

// The query of the game module `id`'s servers, each answer that names no game this program plays
// told as that game's: a `*game` put before the answer's own keys, so a record made of the first
// of them keeps it. A query of no functions for a game whose servers are not asked.
ge::net::ServerQuery hub_browse_query(std::string_view id);

}  // namespace shooters_edge::hub
