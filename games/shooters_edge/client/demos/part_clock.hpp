// A BROADCAST WHOSE MATCH IS IN PARTS (Quake II's: `ClientModule::broadcast_part`): each part is
// one frame of the recording, which counts its frames and tells no other time. The server's
// program goes on in steps of its own beside them, so what else the broadcast holds (the players'
// commands) is timed by when each part came.
//
// ge:summary The stream's clock turned into the recording's, for a broadcast of a match in parts
// ge:keywords part-clock broadcast-part stream-time demo-time commands-track demo_keys
// ge:skill replay
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

namespace shooters_edge::client {

inline constexpr int64_t kBroadcastPartMs = 100;  // a frame of a match sent in parts

// How far the recording's clock is ahead of the stream's at `stream_ms`: what came with a part or
// since the one before it is of that part's frame. `parts`: when each came, the first being frame
// one; `frame_ms`: a frame of the recording.
inline int64_t part_clock_ahead(std::span<const int64_t> parts, int64_t frame_ms,
                                int64_t stream_ms) {
  if (parts.empty()) return 0;
  auto it = std::lower_bound(parts.begin(), parts.end(), stream_ms);
  if (it == parts.end()) --it;
  return (it - parts.begin() + 1) * frame_ms - *it;
}

// The clock of a broadcast read back: in parts, or one whose records tell their own time, which
// counts from where the reading began.
struct BroadcastClock {
  std::vector<int64_t> parts;
  int64_t ahead = 0;  // without parts: the recording's clock less the stream's
  bool told = false;  // `ahead` by a frame's own time, no longer by where the reading began
  int64_t ahead_ms(int64_t stream_ms) const {
    return parts.empty() ? ahead : part_clock_ahead(parts, kBroadcastPartMs, stream_ms);
  }
};

}  // namespace shooters_edge::client
