// QIZMO'S PACKED RECORDINGS (`.qwz`), read: a client recording (`.qwd`) as Qizmo 2.91 stored it,
// in about a tenth of its size. Twenty years of QuakeWorld matches were shared this way.
//
// The file is one coded number with no head, no lengths and no sums. Inside it are the recording's
// own records: a command of the player's, a packet from the server, or the place in the sequence,
// and a last one that says "the end". A packet is either as it came (the map's loading) or told
// by what changed since an earlier packet (qwz_packet.hpp, qwz_state.hpp).
//
// What comes back is a `.qwd` that plays the same, not the one that was packed: times are whole
// milliseconds from the recording's start, and the packets are written anew.
//
// - The player's own Qizmo is needed (qizmo_files.hpp); without it there is one line that says so.
// - A file cut short or damaged gives what was whole before it, and says so; one with nothing whole
//   in it is refused. Nothing in the format tells damage from data, so damage is met as a packet
//   that builds on what is not there.
// - Nobody writes them here: `.mvdz` and the zstd endings are smaller or open to all.
//
// ge:summary Qizmo's packed QuakeWorld recordings (.qwz) read back into a playable .qwd
// ge:keywords qwz qizmo packed-demo compression client-recording qwd is_qwz qwz_unpack
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/games/q1/net/qizmo_files.hpp"

namespace shooters_edge::net {

// Whether `bytes` open as a packed recording does. There is no mark to go by: it is how every one
// begins, told from how the recordings that could begin the same go on.
bool is_qwz(std::span<const uint8_t> bytes);

// The recording in `file`; false with the reason when nothing of it is whole. True with a reason:
// the rest was cut off there.
bool qwz_unpack(std::span<const uint8_t> file, const QizmoFiles& files, std::vector<uint8_t>& out,
                std::string& error);
// With the player's own files, as they are found.
bool qwz_unpack(std::span<const uint8_t> file, std::vector<uint8_t>& out, std::string& error);

}  // namespace shooters_edge::net
