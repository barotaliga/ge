// OUR OWN MESSAGES IN A QUAKE II RECORDING ANYONE CAN PLAY. Our server tells our client more than
// protocol 34 holds (the other players' moves, an item's return, the match's phase, voices), under
// message ids no other program knows: one of them in a recording ends its playback anywhere else.
// So a recording made while joined (`record`) holds each of them as a stuffed console comment,
//
//   //ge <the message's bytes in base64>
//
// which every Quake II client runs as nothing, and which our reader (q2_demo_dm2.cpp) takes back
// out where it stood. What only the live client answers (the settings sheet, a download's archive,
// the logins' key) is left out.
//
// ge:summary Our own messages in a .dm2 as stuffed comments, so other clients play the recording
// ge:keywords q2 dm2 record q2_shared_block q2_hidden_bytes own-message svc hidden comment base64
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_net_ours_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

// Whether `id` is a message of ours: none of the protocol's.
bool q2_own_message(uint8_t id);

// One block as read (`spans`: its messages, q2_demo_dm2.cpp), then `own` (whole messages of ours
// said beside it, such as the player's own voice), appended to the recording `out` with their
// lengths before them: more than one block when the comments take it past the protocol's largest.
void q2_shared_block(std::span<const uint8_t> block, std::span<const DemoSpan> spans,
                     std::span<const uint8_t> own, int protocol, std::vector<uint8_t>& out);

// A block of its own holding `line` as a stuffed line (the date a recording began), appended to
// `out`.
void q2_line_block(std::string_view line, std::vector<uint8_t>& out);

// What a watcher's own ask of the server told beside its stream (a player's slot, his frags and
// his ping, ms): a block with no length before it, hidden as above, which the reader keeps in
// `DemoState::frags` and `ping`.
struct Q2RosterRow {
  int slot = 0, frags = 0, ping_ms = 0;
};
std::vector<uint8_t> q2_roster_block(std::span<const Q2RosterRow> rows);

// The bytes a stuffed line hides, or false when it hides none.
bool q2_hidden_bytes(std::string_view line, std::vector<uint8_t>& out);

}  // namespace shooters_edge::client
