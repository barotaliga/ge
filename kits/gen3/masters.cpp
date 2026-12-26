// The masters told (masters.hpp).
//
// ge:summary A server's masters looked up by name and sent its heartbeats
// ge:keywords masters heartbeat resolve masters_beat
// ge:skill gen3 net
// ge:test tests/gen3_server_desk_test.cpp
#include "gen3/masters.hpp"

#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/udp_socket.hpp"

namespace ge::gen3 {

namespace {

void look_up(ToldMasters& told, const MastersNow& now, std::vector<std::string>& said) {
  told.beats.masters.clear();
  told.names.clear();
  told.beats.next_ms = 0;
  for (const std::string& name : now.names) {
    if (name.empty() || name == "none") continue;
    said.push_back("Looking up the master " + name + ".");
    ge::net::Address to;
    std::string why;
    if (!ge::net::parse_address(name, to) && !ge::net::resolve_ipv4(name, now.port, to, &why)) {
      said.push_back("The master " + name + " was not found.");
      continue;
    }
    told.beats.masters.push_back(to);
    told.names.push_back(name);
    said.push_back("The master " + name + " is at " + ge::net::to_string(to) + ".");
  }
}

}  // namespace

void masters_beat(ToldMasters& told, const MastersNow& now, ge::net::Transport& socket,
                  int64_t now_us, std::vector<std::string>& said) {
  std::string named;
  for (const std::string& name : now.names) named += name + "\n";
  if (named != told.read) {
    told.read = named;
    look_up(told, now, said);
  }
  if (!now.listed) return;
  const std::vector<uint8_t> packet = oob_text(heartbeat_text(now.game_word));
  for (const ge::net::Address& to :
       beats_due(told.beats, now_us / 1000, now.clients, now.max_clients, now.force)) {
    for (size_t i = 0; i < told.names.size(); i++)
      if (told.beats.masters[i] == to)
        said.push_back("Telling the master " + told.names[i] + " this server is up.");
    ge::net::transport_send(socket, to, packet.data(), packet.size(), now_us);
  }
}

}  // namespace ge::gen3
