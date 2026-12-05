// THE REAL-TIME PACE: a dedicated server runs its game's frames on the wall clock, frame `n` due
// `n` frames after the start. When a frame comes late (the machine stalled, the process was
// stopped, a long load), two rules keep the server honest:
// - A HITCH: a frame that began more than `kHitchSeconds` after the one before it is reported on
//   the console as "Hitch warning: <n> msec frame time", n the whole milliseconds between them.
// - A CLAMP: a server more than `kCatchUpSeconds` behind does not run every missed frame back to
//   back; its start moves forward so that it catches up at most that much, and the time beyond it
//   is skipped (the game's clock never sees it).
// Every game's dedicated server paces by this (main.cpp's realtime loop); the rules are pure
// functions of the two times, so a test holds them without a clock.
//
// ge:summary A dedicated server's real-time pace: the hitch warning and the catch-up clamp
// ge:keywords pace realtime hitch hitch-warning catch-up clamp stall frame-time behind skip
// ge:skill net
// ge:test tests/server_pace_test.cpp
#pragma once

#include <string>

namespace ge::server {

inline constexpr double kHitchSeconds = 0.5;    // a gap between two frames' starts past this warns
inline constexpr double kCatchUpSeconds = 5.0;  // at most this much late time is run again

struct PaceCheck {
  long long hitch_ms = 0;  // > 0: the gap to report, in whole milliseconds
  double skip_s = 0;       // > 0: seconds to move the start forward (the time no frame runs for)
};

// `gap_s`: seconds since the previous frame began (0 for the first frame); `behind_s`: how late
// this frame is against its due time (<= 0 on time).
PaceCheck pace_check(double gap_s, double behind_s);

// The console's words for a hitch: "Hitch warning: <ms> msec frame time".
std::string hitch_line(long long hitch_ms);

}  // namespace ge::server
