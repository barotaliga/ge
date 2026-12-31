// The kit's server-message templates instantiated for Return to Castle Wolfenstein's records, once
// a release.
//
// ge:summary Return to Castle Wolfenstein's server messages: the kit's templates, both releases
// ge:keywords rtcw server-message instantiate rtcwsprecords rtcwmprecords
// ge:skill net shooter
// ge:test tests/rtcw_server_message_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_server_message.hpp"

#include "gen3/server_message_impl.hpp"

#define RTCW_INSTANTIATE(R)                                                                        \
  template bool ge::gen3::read_server_message<R>(ge::gen3::ServerStream<R>&, int32_t,              \
                                                 std::span<const uint8_t>, ge::gen3::MessageNews&, \
                                                 std::string&);                                    \
  template void ge::gen3::write_game_state<R>(ge::gen3::BitWriter&,                                \
                                              const ge::gen3::GameState<R>&);                      \
  template void ge::gen3::write_snapshot<R>(ge::gen3::BitWriter&, const ge::gen3::SnapshotOut<R>&, \
                                            const ge::gen3::SnapshotOut<R>*, int,                  \
                                            std::span<const R::Entity>);                           \
  template bool ge::gen3::rewrite_server_message<R>(                                               \
      const ge::gen3::ServerStream<R>&, const ge::gen3::MessageNews&, ge::gen3::BitWriter&);

RTCW_INSTANTIATE(shooters_edge::net::RtcwSpRecords)
RTCW_INSTANTIATE(shooters_edge::net::RtcwMpRecords)
#undef RTCW_INSTANTIATE
