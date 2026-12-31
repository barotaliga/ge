// QUAKE III ARENA'S RECORDING (`.dm_68`, and `.dm_66` and `.dm_67`, the same bytes) READ: a
// client's recording of the server messages it received, which the window plays; our client end
// writes one of what it plays (games/q3/net/q3_net_client.hpp § A RECORDING OF WHAT THE END PLAYS).
// The format and its reader are the third generation's (gen3/demo_file.hpp); these are Quake III
// Arena's names for them over its records.
//
// ge:summary Quake III Arena's names for its recording format read over its records
// ge:keywords q3 demo dm_68 dm_66 dm_67 recording is_q3_demo q3_demo_next q3demoreader block
// ge:keywords q3_demo_append q3_demo_end alias
// ge:keywords q3_demo_facts q3demofacts digest mapname
// ge:skill shooter replay net
// ge:test tests/shooters_edge_q3_demo_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen3/demo_file.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"

namespace shooters_edge::client {

using Q3DemoReader = ge::gen3::DemoReader<net::Q3Records>;
using Q3DemoRead = ge::gen3::DemoRead;
using Q3DemoFacts = ge::gen3::DemoFacts;

// The shared reader for Quake III Arena's records (instantiated in q3_demo_dm68.cpp).
// Another game's recording of the same shape names another protocol; one that names none is read.
inline bool is_q3_demo(std::span<const uint8_t> bytes) {
  if (!ge::gen3::is_demo(bytes)) return false;
  const int protocol = ge::gen3::demo_protocol(bytes);
  return protocol == 0 || (protocol >= 66 && protocol <= net::kQ3Protocol);
}
inline Q3DemoRead q3_demo_next(Q3DemoReader& d, std::string& error) {
  return ge::gen3::demo_next(d, error);
}
inline bool q3_demo_facts(std::span<const uint8_t> file, Q3DemoFacts& out, std::string& error) {
  return ge::gen3::demo_facts<net::Q3Records>(file, out, error);
}
inline void q3_demo_append(std::vector<uint8_t>& file, int32_t sequence,
                           std::span<const uint8_t> message) {
  ge::gen3::demo_append(file, sequence, message);
}
inline void q3_demo_end(std::vector<uint8_t>& file) { ge::gen3::demo_end(file); }

}  // namespace shooters_edge::client
