// Quake III Arena's server end built: the kit's templates (gen3/server_end_impl.hpp) instantiated
// for the game's records and move, here once for every file that uses them.
//
// ge:summary Quake III Arena's server end: the kit's server end instantiated for the game
// ge:keywords q3 server-end instantiate q3endgame
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#include "shooters_edge/games/q3/net/q3_net_server.hpp"

#include "gen3/server_end_impl.hpp"

using shooters_edge::net::Q3EndGame;
using Q3EndRecords = shooters_edge::net::Q3Records;

template void ge::gen3::server_rcon_answer<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&,
                                                      const ge::net::Address&, std::string_view);
template void ge::gen3::server_start<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&,
                                                const ge::gen3::ServerConfig&, ge::gen3::Send);
template bool ge::gen3::server_set_seats<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int,
                                                    std::string&);
template void ge::gen3::server_level<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int32_t);
template void ge::gen3::server_restart<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int32_t);
template ge::gen3::BrowseFacts ge::gen3::server_browse_facts<Q3EndGame>(
    const ge::gen3::ServerEnd<Q3EndGame>&);
template void ge::gen3::server_receive<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&,
                                                  const ge::net::Address&, std::span<const uint8_t>,
                                                  int32_t);
template void ge::gen3::server_frame<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int32_t);
template bool ge::gen3::server_snapshot_due<Q3EndGame>(const ge::gen3::ServerEnd<Q3EndGame>&, int,
                                                       int32_t);
template void ge::gen3::server_snapshot<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int,
                                                   const ge::gen3::SnapshotOut<Q3EndRecords>&,
                                                   int32_t);
template void ge::gen3::server_command<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int,
                                                  std::string_view);
template void ge::gen3::server_set_string<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int,
                                                     std::string_view, uint64_t);
template void ge::gen3::server_drop<Q3EndGame>(ge::gen3::ServerEnd<Q3EndGame>&, int,
                                               std::string_view);
