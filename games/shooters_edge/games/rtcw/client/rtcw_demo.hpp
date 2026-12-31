// RETURN TO CASTLE WOLFENSTEIN'S RECORDING (`.dm_49` in single player, `.dm_60` in multiplayer)
// READ: a client's recording of the server messages it received. The file's blocks and their
// reader are the third generation's (gen3/demo_file.hpp); these are the game's names for them
// over each release's records (games/rtcw/server/rtcw_server_message.hpp), so a recording reads
// with the game's wider limits (2048 config strings, 256 commands, 32768-byte messages).
//
// ge:summary Return to Castle Wolfenstein's recording format read over each release's records
// ge:keywords rtcw demo dm_49 dm_60 recording is_rtcw_demo rtcw_demo_next rtcwdemoreader
// ge:keywords rtcw_demo_facts rtcw_demo_append rtcw_demo_end block digest mapname
// ge:skill replay net
// ge:test tests/rtcw_demo_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen3/demo_file.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_server_message.hpp"

namespace shooters_edge::client {

template <class R>
using RtcwDemoReader = ge::gen3::DemoReader<R>;
using RtcwDemoRead = ge::gen3::DemoRead;
using RtcwDemoFacts = ge::gen3::DemoFacts;

// The shared reader for the game's records (instantiated in rtcw_demo.cpp for both releases).
inline bool is_rtcw_demo(std::span<const uint8_t> bytes) { return ge::gen3::is_demo(bytes); }
template <class R>
RtcwDemoRead rtcw_demo_next(RtcwDemoReader<R>& d, std::string& error) {
  return ge::gen3::demo_next(d, error);
}
template <class R>
bool rtcw_demo_facts(std::span<const uint8_t> file, RtcwDemoFacts& out, std::string& error) {
  return ge::gen3::demo_facts<R>(file, out, error);
}
inline void rtcw_demo_append(std::vector<uint8_t>& file, int32_t sequence,
                             std::span<const uint8_t> message) {
  ge::gen3::demo_append(file, sequence, message);
}
// The date a game state's `block` (its sequence, its length, its message) says the recording began.
inline bool rtcw_demo_began(std::span<const uint8_t> block, std::string& date) {
  constexpr size_t kHeads = 8;
  if (block.size() <= kHeads) return false;
  const std::span<const uint8_t> message = block.subspan(kHeads);
  return ge::classic::read_game_state_start(
      {reinterpret_cast<const char*>(message.data()), message.size()}, date);
}
inline void rtcw_demo_end(std::vector<uint8_t>& file) { ge::gen3::demo_end(file); }

}  // namespace shooters_edge::client
