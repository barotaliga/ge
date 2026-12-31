// ge:summary Quake III Arena's status and master asks for the engine's server list
// ge:keywords q3 server-list getstatus getservers master q3_query mode
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_browse_test.cpp
#include "shooters_edge/games/q3/net/q3_list.hpp"

#include <cstdlib>
#include <string_view>

#include "gen3/server_list.hpp"
#include "net/packet.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {
namespace {

constexpr const char* kModes[] = {"ffa", "duel",    "single",   "team",
                                  "ctf", "oneflag", "overload", "harvester"};
constexpr std::string_view kOwnNames[] = {"baseq3"};
constexpr ge::gen3::ListedGame kListed{
    .protocol = kQ3Protocol, .modes = kModes, .own_names = kOwnNames};

}  // namespace

ge::net::ServerQuery q3_query() {
  ge::net::ServerQuery q = ge::gen3::listed_query<kListed>();
  q.protocol = ge::net::protocol_id("shooters_edge", 1);  // our servers' beats (sv_master)
  q.listing = listing_protocol("q3");                     // the rendezvous's list (sv_rendezvous)
  return q;
}

Plays q3_plays(const ge::net::ServerInfo& info) {
  for (const auto& [key, value] : info.keys) {
    if (key != "protocol") continue;
    const int p = std::atoi(value.c_str());
    return (p >= 43 && p <= 48) || (p >= 66 && p <= 71) ? Plays::yes : Plays::no;
  }
  return Plays::maybe;
}

}  // namespace shooters_edge::net
