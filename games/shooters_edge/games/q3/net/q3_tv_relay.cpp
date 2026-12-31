// Our TV for Quake III Arena built: the shared relay (net/gen3_tv_relay_impl.hpp) instantiated.
//
// ge:summary Our TV for Quake III Arena: the shared relay instantiated, its seat and its conversion
// ge:keywords q3 tv relay instantiate seat user-info conversion
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#include "shooters_edge/games/q3/net/q3_tv_relay.hpp"

#include "shooters_edge/games/q3/net/q3_demo_convert.hpp"
#include "shooters_edge/net/gen3_tv_relay_impl.hpp"

namespace shooters_edge::net {

template void gen3_tv_relay_open(Q3TvRelay&, ge::net::Transport&, ge::net::Transport&,
                                 const ge::net::Address&, const Q3TvRelayConfig&, int64_t);
template void gen3_tv_relay_watch(Q3TvRelay&, ge::net::Transport&, ge::net::Transport&,
                                  const ge::net::Address&, const Q3TvRelayConfig&, int64_t);
template bool gen3_tv_relay_play(Q3TvRelay&, ge::net::Transport&, std::span<const uint8_t>,
                                 const Q3TvRelayConfig&, std::string&);
template void gen3_tv_relay_serve_wire(Q3TvRelay&, ge::net::Transport&, int);
template void gen3_tv_relay_update(Q3TvRelay&, int64_t);
template void gen3_tv_relay_close(Q3TvRelay&, int64_t);
template std::string gen3_tv_relay_status(const Q3TvRelay&);

std::string Q3Relayed::seat_info(const std::string& name, const std::string& password) {
  const std::string info = "\\name\\" + name + "\\rate\\25000\\snaps\\40\\team\\s";
  return password.empty() ? info : info + "\\password\\" + password;
}
void Q3Relayed::eye(const Q3ServerStream& stream, const Q3Snapshot& snap, int player,
                    Q3TvState& out) {
  q3_tv_from_eye(stream, snap, player, out);
}
bool Q3Relayed::from_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& stream,
                          std::string& error) {
  Q3ConvertNotes notes;
  return q3_demo_to_replay(recording, stream, notes, error);
}

}  // namespace shooters_edge::net
