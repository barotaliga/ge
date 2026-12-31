// WHAT A HUB SAYS OF THE SERVERS IT WATCHES (docs/hub.md § The API, `/v1/servers`), read for the
// server browser page: each server's last answer with its age, the relays that broadcast its match
// and the streams a viewer can join. A hub asks everybody all day, so one small question to it
// fills a list that would take a question to each.
//
// ge:summary A hub's /v1/servers answer read as servers for the browser page's list
// ge:keywords hub-source sb_hubs hub-servers read_hub_servers server-browser json streams relays
// ge:skill net
// ge:test tests/serverlist_hub_servers_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/server_list.hpp"

namespace ge::serverlist {

struct HubServer {
  net::Address address;
  std::string game;   // as the hub names it in its stills' paths; "": it does not say
  int64_t age_s = 0;  // since the server answered the hub
  net::ServerInfo info;
  std::vector<net::StatusStream> streams;
};

// The servers in `json` that answered the hub and have an address; false for text that is no such
// answer. For a thread of its own: a hub of hundreds of servers takes several milliseconds.
bool read_hub_servers(std::string_view json, std::vector<HubServer>& out);

}  // namespace ge::serverlist
