// The shared client recording's reader instantiated for both releases' records.
//
// ge:summary Return to Castle Wolfenstein's recording format: the shared reader instantiated
// ge:keywords rtcw demo dm_49 dm_60 instantiate rtcwsprecords rtcwmprecords
// ge:skill replay net
// ge:test tests/rtcw_demo_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"

#include "gen3/demo_file_impl.hpp"

using shooters_edge::net::RtcwMpRecords;
using shooters_edge::net::RtcwSpRecords;

#define RTCW_INSTANTIATE(R)                                                                   \
  template ge::gen3::DemoRead ge::gen3::demo_next<R>(ge::gen3::DemoReader<R>&, std::string&); \
  template bool ge::gen3::demo_facts<R>(std::span<const uint8_t>, ge::gen3::DemoFacts&,       \
                                        std::string&);
RTCW_INSTANTIATE(RtcwSpRecords)
RTCW_INSTANTIATE(RtcwMpRecords)
#undef RTCW_INSTANTIATE
