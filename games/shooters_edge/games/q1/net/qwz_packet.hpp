// A PACKET OF A `.qwz` written back as the server sent it (qwz.hpp): the recording player, then
// message by message until the one that says "no more", each field read against its own row of
// bounds and told apart from what the memory (qwz_state.hpp) holds of an earlier packet.
//
// ge:summary One coded packet of a .qwz recording written back as QuakeWorld's own messages
// ge:keywords qwz packet playerinfo packetentities sound temp-entity nails print dictionary
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/q1/net/qizmo_files.hpp"
#include "shooters_edge/games/q1/net/qwz_coder.hpp"
#include "shooters_edge/games/q1/net/qwz_state.hpp"

namespace shooters_edge::net::qwz {

enum class PacketEnd : uint8_t {
  whole,
  lone,     // the recording player and nothing else
  damaged,  // it builds on what no packet said; `error` says what
};

// The packet numbered `sequence` read off `in` into `out`, and the memory brought up to it.
PacketEnd read_packet(SymbolReader& in, const QizmoFiles& files, Memory& memory, uint32_t sequence,
                      std::vector<uint8_t>& out, std::string& error);

}  // namespace shooters_edge::net::qwz
