// Return to Castle Wolfenstein's client end built: the kit's templates (gen3/client_end_impl.hpp)
// instantiated for both releases, here once for every file that uses them.
//
// ge:summary Return to Castle Wolfenstein's client end: the kit's client end instantiated for both
// ge:summary releases
// ge:keywords rtcw client-end instantiate rtcwendgame
// ge:skill net shooter
// ge:test tests/rtcw_net_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"

#include "gen3/client_end_impl.hpp"

#define RTCW_INSTANTIATE(G)                                                                       \
  template void ge::gen3::client_start<G>(ge::gen3::ClientEnd<G>&, const ge::gen3::ClientConfig&, \
                                          ge::gen3::Send);                                        \
  template void ge::gen3::client_connect<G>(ge::gen3::ClientEnd<G>&, const ge::net::Address&,     \
                                            int32_t);                                             \
  template void ge::gen3::client_receive<G>(ge::gen3::ClientEnd<G>&, const ge::net::Address&,     \
                                            std::span<const uint8_t>, int32_t);                   \
  template void ge::gen3::client_frame<G>(ge::gen3::ClientEnd<G>&, int32_t);                      \
  template void ge::gen3::client_move<G>(ge::gen3::ClientEnd<G>&, const typename G::Command&,     \
                                         int32_t);                                                \
  template void ge::gen3::client_idle<G>(ge::gen3::ClientEnd<G>&, int32_t);                       \
  template void ge::gen3::client_command<G>(ge::gen3::ClientEnd<G>&, std::string_view);           \
  template void ge::gen3::client_fetch<G>(ge::gen3::ClientEnd<G>&, std::string_view);             \
  template void ge::gen3::client_record<G>(ge::gen3::ClientEnd<G>&);                              \
  template void ge::gen3::client_record_stop<G>(ge::gen3::ClientEnd<G>&);                         \
  template void ge::gen3::client_set_info<G>(ge::gen3::ClientEnd<G>&, std::string_view);          \
  template void ge::gen3::client_disconnect<G>(ge::gen3::ClientEnd<G>&, int32_t);
RTCW_INSTANTIATE(shooters_edge::net::RtcwSpEndGame)
RTCW_INSTANTIATE(shooters_edge::net::RtcwMpEndGame)
#undef RTCW_INSTANTIATE
