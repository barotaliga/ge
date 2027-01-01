// ge:summary The two clocks of a match kept as a replay file: the file's and the game's own
// ge:keywords tv-clock server-time stream-time clock-ahead settle-frames commands-track
// ge:skill gen3 replay
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::gen3 {

// Where the game's own clock (a snapshot's `server_time`) went ahead of the replay file's (its
// chunks', the server program's): the rules settle a level before its first frame, so by a little
// more with each level. What else the file's tracks tell (the players' commands) is timed by it.
struct TvClockStep {
  int64_t stream_ms = 0;  // from here
  int64_t ahead_ms = 0;   // by this much
};
// How far ahead the game's clock is at `stream_ms`.
inline int64_t tv_clock_ahead(std::span<const TvClockStep> steps, int64_t stream_ms) {
  int64_t ahead = steps.empty() ? 0 : steps.front().ahead_ms;
  for (const TvClockStep& s : steps)
    if (s.stream_ms <= stream_ms) ahead = s.ahead_ms;
  return ahead;
}
// A frame's two clocks, kept where the difference changes.
inline void tv_clock_step(std::vector<TvClockStep>& steps, int64_t stream_ms, int64_t server_ms) {
  const int64_t ahead = server_ms - stream_ms;
  if (steps.empty() || steps.back().ahead_ms != ahead) steps.push_back({stream_ms, ahead});
}

}  // namespace ge::gen3
