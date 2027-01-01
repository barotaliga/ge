// THE CLIENT'S DOWNLOAD SETTINGS, read at each `connect`: files from the web address a server
// names (`cl_http` and its kin: shooters_edge/classic/content/web_downloads.hpp) and a map fetched
// file by file kept as its map pack (`cl_map_pack`: classic/content/downloads.hpp). One
// registration for every game the window joins.
//
// ge:summary The client's download settings: cl_http and its kin, cl_map_pack; one registration
// ge:keywords cl_http cl_http_filelists cl_http_proxy cl_http_url
// ge:keywords cl_http_maxrate cl_http_maxsize cl_http_timeout
// ge:keywords cl_map_pack download-settings add_download_cvars
// ge:keywords cl_map_sources add_map_sources_cvar map-sites per-game
// ge:skill net console
// ge:test tests/shooters_edge_map_pack_offer_test.cpp
#pragma once

namespace ge::console {
class Console;
}

namespace shooters_edge::net {

void add_download_cvars(ge::console::Console& con);
// `cl_map_sources` (map_sites.hpp) with the game's own sites, in its layer: each game keeps its own
// list, and a game that names none asks nobody.
void add_map_sources_cvar(ge::console::Console& con, const char* sites);

}  // namespace shooters_edge::net
