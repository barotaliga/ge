// Return to Castle Wolfenstein's server end built: the kit's templates (gen3/server_end_impl.hpp)
// instantiated for both releases, here once for every file that uses them.
//
// ge:summary Return to Castle Wolfenstein's server end: the kit's server end instantiated for both
// ge:summary releases
// ge:keywords rtcw server-end instantiate rtcwendgame
// ge:skill net shooter
// ge:test tests/rtcw_net_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"

#include "gen3/server_end_impl.hpp"

#define RTCW_INSTANTIATE(G)                                                                       \
  template void ge::gen3::server_rcon_answer<G>(ge::gen3::ServerEnd<G>&, const ge::net::Address&, \
                                                std::string_view);                                \
  template void ge::gen3::server_start<G>(ge::gen3::ServerEnd<G>&, const ge::gen3::ServerConfig&, \
                                          ge::gen3::Send);                                        \
  template bool ge::gen3::server_set_seats<G>(ge::gen3::ServerEnd<G>&, int, std::string&);        \
  template void ge::gen3::server_level<G>(ge::gen3::ServerEnd<G>&, int32_t);                      \
  template void ge::gen3::server_restart<G>(ge::gen3::ServerEnd<G>&, int32_t);                    \
  template ge::gen3::BrowseFacts ge::gen3::server_browse_facts<G>(const ge::gen3::ServerEnd<G>&); \
  template void ge::gen3::server_receive<G>(ge::gen3::ServerEnd<G>&, const ge::net::Address&,     \
                                            std::span<const uint8_t>, int32_t);                   \
  template void ge::gen3::server_frame<G>(ge::gen3::ServerEnd<G>&, int32_t);                      \
  template bool ge::gen3::server_snapshot_due<G>(const ge::gen3::ServerEnd<G>&, int, int32_t);    \
  template void ge::gen3::server_snapshot<G>(                                                     \
      ge::gen3::ServerEnd<G>&, int, const ge::gen3::SnapshotOut<typename G::Records>&, int32_t);  \
  template void ge::gen3::server_command<G>(ge::gen3::ServerEnd<G>&, int, std::string_view);      \
  template void ge::gen3::server_set_string<G>(ge::gen3::ServerEnd<G>&, int, std::string_view,    \
                                               uint64_t);                                         \
  template void ge::gen3::server_drop<G>(ge::gen3::ServerEnd<G>&, int, std::string_view);
RTCW_INSTANTIATE(shooters_edge::net::RtcwSpEndGame)
RTCW_INSTANTIATE(shooters_edge::net::RtcwMpEndGame)
#undef RTCW_INSTANTIATE
