// Quake III Arena's client end built: the kit's templates (gen3/client_end_impl.hpp) instantiated
// for the game's records and move, here once for every file that uses them.
//
// ge:summary Quake III Arena's client end: the kit's client end instantiated for the game
// ge:keywords q3 client-end instantiate q3endgame
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#include "shooters_edge/games/q3/net/q3_net_client.hpp"

#include "gen3/client_end_impl.hpp"

using shooters_edge::net::Q3EndGame;
using Q3ClientEndOf = ge::gen3::ClientEnd<Q3EndGame>;

template void ge::gen3::client_start<Q3EndGame>(Q3ClientEndOf&, const ge::gen3::ClientConfig&,
                                                ge::gen3::Send);
template void ge::gen3::client_connect<Q3EndGame>(Q3ClientEndOf&, const ge::net::Address&, int32_t);
template void ge::gen3::client_receive<Q3EndGame>(Q3ClientEndOf&, const ge::net::Address&,
                                                  std::span<const uint8_t>, int32_t);
template void ge::gen3::client_frame<Q3EndGame>(Q3ClientEndOf&, int32_t);
template void ge::gen3::client_move<Q3EndGame>(Q3ClientEndOf&, const Q3EndGame::Command&, int32_t);
template void ge::gen3::client_idle<Q3EndGame>(Q3ClientEndOf&, int32_t);
template void ge::gen3::client_command<Q3EndGame>(Q3ClientEndOf&, std::string_view);
template void ge::gen3::client_fetch<Q3EndGame>(Q3ClientEndOf&, std::string_view);
template void ge::gen3::client_record<Q3EndGame>(Q3ClientEndOf&);
template void ge::gen3::client_record_stop<Q3EndGame>(Q3ClientEndOf&);
template void ge::gen3::client_set_info<Q3EndGame>(Q3ClientEndOf&, std::string_view);
template void ge::gen3::client_disconnect<Q3EndGame>(Q3ClientEndOf&, int32_t);
