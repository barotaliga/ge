// A QUAKE II SERVER'S BROADCAST WATCHED LIVE (`ClientModule::live_eye`; tv_live.hpp drives it): the
// growing stream's multiview part (games/q2/net/q2_tv_picture.hpp) read block by block and written
// as one player's protocol 34 recording, which the demo reader plays as it grows. A stream joined
// late starts at its first keyframe; another player's eye starts again with a whole signon.
//
//   auto eye = q2_live_eye(stream);  every frame: eye->more(stream, recording, error);
//
// ge:summary A Quake II server's live broadcast read as one player's growing recording
// ge:keywords q2 live-eye q2_live_eye growing-stream tv-live broadcast mvd2 follow-player
// ge:skill replay net shooter
// ge:test tests/shooters_edge_q2_record_server_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

// An eye on `stream`, its header whole; null when no Quake II server of ours wrote it.
std::unique_ptr<LiveEye> q2_live_eye(std::span<const uint8_t> stream);

}  // namespace shooters_edge::client
