// The game's sample match: a second of multiplayer told in code, with no pack. Two sides' soldiers
// pass each other, and the recording is the first one's. The test every ported game stands to plays
// it, so that both are found on the live map.
//
// ge:summary Return to Castle Wolfenstein's sample match: two named players, a second, in code
// ge:keywords rtcw sample_recording rtcw_sample_match live-map recording fixture two-players
// ge:skill replay testing
// ge:test tests/shooters_edge_live_map_games_test.cpp
#pragma once

#include <cstdint>
#include <vector>

namespace shooters_edge::client {

// `ClientModule::sample_recording`.
std::vector<uint8_t> rtcw_sample_match();

}  // namespace shooters_edge::client
