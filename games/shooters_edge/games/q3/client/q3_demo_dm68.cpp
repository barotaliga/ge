// The shared client recording's reader instantiated for Quake III Arena's records.
//
// ge:summary Quake III Arena's recording format: the shared reader instantiated for its records
// ge:keywords q3 demo dm_68 instantiate q3records
// ge:skill shooter replay net
// ge:test tests/shooters_edge_q3_demo_test.cpp
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"

#include "gen3/demo_file_impl.hpp"

using shooters_edge::net::Q3Records;

template ge::gen3::DemoRead ge::gen3::demo_next<Q3Records>(ge::gen3::DemoReader<Q3Records>&,
                                                           std::string&);
template bool ge::gen3::demo_facts<Q3Records>(std::span<const uint8_t>, ge::gen3::DemoFacts&,
                                              std::string&);
