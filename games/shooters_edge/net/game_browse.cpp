// JOIN A GAME in the loaded game's words (game_browse.hpp).
//
// ge:summary The server list's protocol, ports and routes picked by the loaded game's id
// ge:keywords server-browser join-a-game browse_for q2 qw lan-ports master-port
// ge:skill net ui
// ge:test tests/shooters_edge_q2_browse_test.cpp
#include "shooters_edge/net/game_browse.hpp"

#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/net/qw_browse.hpp"
#include "shooters_edge/q2/net/q2_browse.hpp"

namespace shooters_edge::net {

void browse_for(menu::ServersPage& page, std::string_view game_id, const std::string* basedir) {
  if (basedir != nullptr) page.set_masters(qw_install_masters(*basedir));
  if (game_id == "q2") {
    page.set_query(q2_query());
    page.set_routes({});
    page.set_lan_ports(kQ2LanFirstPort, kQ2LanLastPort);
    page.set_master_port(kQ2MasterPort);
    return;
  }
  page.set_query(qw_query());
  page.set_routes(qw_route_query());
  page.set_lan_ports(kLanFirstPort, kLanLastPort);
  page.set_master_port(kQwMasterPort);
}

}  // namespace shooters_edge::net
