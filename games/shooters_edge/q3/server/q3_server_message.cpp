// The shared server messages' templates instantiated for Quake III Arena's records.
//
// ge:summary Quake III Arena's server messages: the shared templates instantiated for its records
// ge:keywords q3 server-message instantiate q3records
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_server_message_test.cpp
#include "shooters_edge/q3/server/q3_server_message.hpp"

#include "gen3/server_message_impl.hpp"

using shooters_edge::net::Q3Records;

template bool ge::gen3::read_server_message<Q3Records>(ge::gen3::ServerStream<Q3Records>&, int32_t,
                                                       std::span<const uint8_t>,
                                                       ge::gen3::MessageNews&, std::string&);
template void ge::gen3::write_game_state<Q3Records>(ge::gen3::BitWriter&,
                                                    const ge::gen3::GameState<Q3Records>&);
template void ge::gen3::write_snapshot<Q3Records>(ge::gen3::BitWriter&,
                                                  const ge::gen3::SnapshotOut<Q3Records>&,
                                                  const ge::gen3::SnapshotOut<Q3Records>*, int,
                                                  std::span<const Q3Records::Entity>);
template bool ge::gen3::rewrite_server_message<Q3Records>(const ge::gen3::ServerStream<Q3Records>&,
                                                          const ge::gen3::MessageNews&,
                                                          ge::gen3::BitWriter&);
