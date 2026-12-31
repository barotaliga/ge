// Quake III Arena's two ends on a transport (q3_host.hpp): the kit games' host and join
// (net/gen3_host.hpp) over its end game.
//
// ge:summary Quake III Arena's host and join: the kit games' templates over its end game
// ge:keywords q3 host join pump tunnel offer refusal native-only carried
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_host_test.cpp
#include "shooters_edge/games/q3/net/q3_host.hpp"

#include <span>
#include <string>

namespace shooters_edge::net {

bool q3_host_open(Q3Host& host, ge::net::Transport& socket, const Q3HostConfig& config,
                  std::string& error) {
  return gen3_host_open(host, socket, config, error);
}
void q3_host_frame(Q3Host& host, int64_t now_us) { gen3_host_frame(host, now_us); }
void q3_host_flush(Q3Host& host, int64_t now_us) { gen3_host_flush(host, now_us); }
bool q3_host_carried(const Q3Host& host, int slot) { return gen3_host_carried(host, slot); }

void q3_join_start(Q3Join& join, ge::net::Transport& socket, const Q3ClientConfig& config,
                   const ge::net::Address& server, bool native, uint64_t node_seed,
                   int64_t now_us) {
  gen3_join_start(join, socket, config, server, native, node_seed, now_us);
}
void q3_join_start_through(Q3Join& join, ge::net::Transport& socket, const Q3ClientConfig& config,
                           std::span<const ge::net::Address> hops, const ge::net::Address& server,
                           bool native, uint64_t node_seed, int64_t now_us) {
  gen3_join_start_through(join, socket, config, hops, server, native, node_seed, now_us);
}
void q3_join_frame(Q3Join& join, int64_t now_us) { gen3_join_frame(join, now_us); }
void q3_join_flush(Q3Join& join, int64_t now_us) { gen3_join_flush(join, now_us); }
bool q3_join_carried(const Q3Join& join) { return gen3_join_carried(join); }

}  // namespace shooters_edge::net
