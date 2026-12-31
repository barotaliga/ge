// QUAKE II'S CONVERSIONS (client/demos/demo_convert.cpp asks through Quake II's row of the client's
// module table, client_module.hpp): a recording of an older protocol rewritten as protocol 34
// (q2_demo_convert.cpp, an extended one q2_demo_convert_ext.cpp), one view made a multiview
// recording (q2_demo_convert_mvd2.cpp) and a multiview recording ridden as one player's view
// (q2_demo_mvd2.cpp).
//
// ge:summary Quake II's recording conversions: to protocol 34, to .mvd2, and .mvd2 to one view
// ge:keywords q2 demo-convert dm2 mvd2 protocol-34 q2_convert_stream q2_to_34_stream
// ge:keywords q2_to_mvd2_stream mvd2_to_q2_stream extended_block_to_34 client-module
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_convert_test.cpp
#pragma once

#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo_convert.hpp"

namespace shooters_edge::client {

// The stream from `from` to `to` when the pair is Quake II's; null when it is not.
std::unique_ptr<ConvertStream> q2_convert_stream(DemoFormat from, DemoFormat to);

std::unique_ptr<ConvertStream> q2_to_34_stream();
// One block of an extended Quake II recording (3434 to 3436), its messages `spans` already read
// into `d`, rewritten as protocol 34's blocks (q2_demo_convert_ext.cpp). False with the reason.
bool extended_block_to_34(const Demo& d, std::span<const uint8_t> body,
                          const std::vector<DemoSpan>& spans, ConvertNotes& notes,
                          std::vector<std::vector<uint8_t>>& blocks, std::string& error);
// Quake II's multiview recording (.mvd2) as one player's view, protocol 34 (q2_demo_mvd2.cpp).
std::unique_ptr<ConvertStream> mvd2_to_q2_stream();
// A Quake II recording of one view to a multiview recording (.mvd2), its source made protocol 34
// first (q2_demo_convert_mvd2.cpp).
std::unique_ptr<ConvertStream> q2_to_mvd2_stream();

}  // namespace shooters_edge::client
