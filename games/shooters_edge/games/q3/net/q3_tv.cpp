// The shared multi-view broadcast instantiated for Quake III Arena (q3_tv.hpp).
//
// ge:summary Quake III Arena's multi-view broadcast: the shared stream instantiated for it
// ge:keywords q3 tv multi-view instantiate q3records
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_test.cpp
#include "shooters_edge/games/q3/net/q3_tv.hpp"

#include "gen3/tv_impl.hpp"

using shooters_edge::net::Q3TvGame;

template void ge::gen3::tv_write_keyframe<Q3TvGame>(const ge::gen3::TvState<Q3TvGame>&,
                                                    std::vector<uint8_t>&);
template void ge::gen3::tv_write_frame<Q3TvGame>(const ge::gen3::TvState<Q3TvGame>&,
                                                 const ge::gen3::TvState<Q3TvGame>&,
                                                 std::vector<uint8_t>&);
template bool ge::gen3::tv_read<Q3TvGame>(ge::gen3::TvState<Q3TvGame>&, std::span<const uint8_t>,
                                          std::string&);
template void ge::gen3::tv_view<Q3TvGame>(const ge::gen3::TvState<Q3TvGame>&, int,
                                          std::vector<uint8_t>&);
