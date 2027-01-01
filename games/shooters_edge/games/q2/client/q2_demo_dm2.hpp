// QUAKE II'S RECORDING FORMAT read by the shared demo reader (client/demos/demo.hpp): whether bytes
// open as one, its stream begun for blocks still coming, its next frame, and one message's end.
// Quake II's row of the client's module table (q2_module.cpp) hands these to the shared reader.
//
// ge:summary Quake II's recording format for the shared demo reader: open, stream, next frame
// ge:keywords q2 demo dm2 is_q2_demo next_q2 q2_stream_begin q2_message_end recording
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_q2_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

// Whether `bytes` opens as one (its first block's length and the server data's protocol; the rest
// may still be on its way), and its next frame.
bool is_q2_demo(std::span<const uint8_t> bytes);
// Where the server data starts in `block` (a block without its length), or `kNoServerData`: first
// in it, or behind the short messages a server writes before it in the same block (a console
// command stuffed to the client as it signs on, a print).
inline constexpr size_t kNoServerData = static_cast<size_t>(-1);
size_t q2_server_data_at(std::span<const uint8_t> block);
// Whether the block `b` starts with carries an extended protocol's server data: its blocks then run
// to 32768 bytes.
bool q2_opens_extended(std::span<const uint8_t> b);
DemoRead next_q2(Demo& d, std::string& error);
// `d` set up to read Quake II format from blocks appended to `d.bytes` as they come (a live
// connection's payloads); open_demo does the same for a file. The stream plays through
// `q2_stream_module`, the window's module row, which names itself there as the program starts
// (q2_module.cpp); a network client built without the window leaves it empty.
void q2_stream_begin(Demo& d);
extern const ClientModule* q2_stream_module;
// The end of the one protocol 34 message at `at` in `b` (its id first), found by reading it into
// `scratch` (a stream begun with q2_stream_begin, never shown): what Quake II's later protocols
// copy as they are (games/q2/net/q2_proto_in.hpp). False with the reason.
bool q2_message_end(Demo& scratch, std::span<const uint8_t> b, size_t at, size_t& end,
                    std::string& error);

}  // namespace shooters_edge::client
