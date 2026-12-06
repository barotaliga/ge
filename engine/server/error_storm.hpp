// ERRORS IN A ROW: a game's recoverable error drops its players and the server goes on (main.cpp,
// `ServerGame::drop_error`), but one that comes back at once is no longer recoverable: the
// server would only drop and reload in a loop. `kStormErrors` errors, each within `kStormGapUs` of
// the one before, make the last one fatal, as `sv_fatalerror 1` makes every one: the process
// ends with the text and an exit code a supervisor restarts it on. A gap longer than that starts
// the count again.
//
// ge:summary Errors in a row: the fourth recoverable error within 100 ms of the last made fatal
// ge:keywords error-storm drop-error fatal recoverable-error errors-in-a-row error_storm
// ge:skill net
// ge:test tests/server_error_storm_test.cpp
#pragma once

#include <cstdint>

namespace ge::server {

inline constexpr int kStormErrors = 4;           // the error in a row that is fatal
inline constexpr int64_t kStormGapUs = 100'000;  // at most this long after the one before

struct ErrorStorm {
  int in_row = 0;        // errors in the current row
  int64_t last_us = -1;  // when the last one came (-1: none yet)
};

// An error came at `now_us` (a steady clock): true when it is the one that makes a storm (the
// count then starts again).
inline bool error_storm(ErrorStorm& s, int64_t now_us) {
  s.in_row = s.last_us >= 0 && now_us - s.last_us <= kStormGapUs ? s.in_row + 1 : 1;
  s.last_us = now_us;
  if (s.in_row < kStormErrors) return false;
  s.in_row = 0;
  s.last_us = -1;
  return true;
}

}  // namespace ge::server
