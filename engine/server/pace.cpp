// The real-time pace's two rules (pace.hpp): the hitch warning and the catch-up clamp.
//
// ge:summary The hitch warning and the catch-up clamp of a dedicated server's real-time pace
// ge:keywords pace realtime hitch hitch-warning catch-up clamp stall
// ge:skill net
// ge:test tests/server_pace_test.cpp
#include "server/pace.hpp"

namespace ge::server {

PaceCheck pace_check(double gap_s, double behind_s) {
  PaceCheck p;
  // Whole milliseconds, rounded down: a gap of 0.5009 s is 500 msec, the threshold's own value.
  if (gap_s > kHitchSeconds) p.hitch_ms = static_cast<long long>(gap_s * 1000.0);
  if (behind_s > kCatchUpSeconds) p.skip_s = behind_s - kCatchUpSeconds;
  return p;
}

std::string hitch_line(long long hitch_ms) {
  return "Hitch warning: " + std::to_string(hitch_ms) + " msec frame time";
}

}  // namespace ge::server
