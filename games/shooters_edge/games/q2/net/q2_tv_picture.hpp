// THE MATCH ITSELF IN QUAKE II'S BROADCAST FRAMES (q2_game_tv.hpp): a frame or a keyframe of the
// server core's recording may open with the match's multiview stream (games/q2/server/q2_mvd2.hpp's
// bytes), before every player's state. The part is a byte 2 (a state begins with 0 or 1, so a
// frame without the part is told from one with it), the stream's length in 32 bits, and that many
// bytes: a keyframe's are a whole recording's beginning (the magic and the game state), a
// frame's the blocks since the frame before.
//
// ge:summary The multiview stream inside Quake II's broadcast frames: the part put in and read
// ge:keywords q2 tv-frame broadcast mvd2 multiview-part q2_put_tv_picture q2_tv_picture
// ge:skill net replay shooter
// ge:test tests/shooters_edge_q2_record_server_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace shooters_edge::net {

inline constexpr uint8_t kQ2PictureMark = 2;
inline constexpr size_t kQ2PictureHead = 5;

// `stream` put at `out`'s end as the part; nothing for an empty one.
inline void q2_put_tv_picture(std::vector<uint8_t>& out, std::span<const uint8_t> stream) {
  if (stream.empty()) return;
  out.push_back(kQ2PictureMark);
  for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(stream.size() >> (8 * k)));
  out.insert(out.end(), stream.begin(), stream.end());
}

// The part a frame opens with: its stream, and in `size` the bytes the part takes (0 and an empty
// stream when the frame has none). False when the part is longer than the frame.
inline bool q2_tv_picture(std::span<const uint8_t> frame, std::span<const uint8_t>& stream,
                          size_t& size) {
  stream = {};
  size = 0;
  if (frame.empty() || frame[0] != kQ2PictureMark) return true;
  if (frame.size() < kQ2PictureHead) return false;
  size_t n = 0;
  for (size_t k = 0; k < 4; k++) n |= static_cast<size_t>(frame[1 + k]) << (8 * k);
  if (n > frame.size() - kQ2PictureHead) return false;
  stream = frame.subspan(kQ2PictureHead, n);
  size = kQ2PictureHead + n;
  return true;
}

}  // namespace shooters_edge::net
