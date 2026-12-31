// Quake's recordings cut to a stretch of their time (client/demos/demo_trim.hpp): the single-player
// demo (q1_trim_single.cpp) and the QuakeWorld client's (qw_trim.cpp).
//
// ge:summary Quake's two one-player recordings cut to a stretch: declarations
// ge:keywords trim cut dem qwd q1_trim_single qw_trim_client
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo_trim.hpp"

namespace shooters_edge::client {

bool q1_trim_single(const std::vector<uint8_t>& recording, const TrimRange& range,
                    std::vector<uint8_t>& out, std::string& error);
bool qw_trim_client(const std::vector<uint8_t>& recording, const TrimRange& range,
                    std::vector<uint8_t>& out, std::string& error);

}  // namespace shooters_edge::client
