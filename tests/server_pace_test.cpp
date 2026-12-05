// Tests: a dedicated server's real-time pace (engine/server/pace.hpp): the hitch warning past
// half a second between frames, its words, and the catch-up clamp at five seconds behind.
//
// ge:summary Tests: the hitch warning's threshold and words, the catch-up clamp's skip
// ge:keywords test pace hitch hitch-warning catch-up clamp realtime
// ge:skill net testing
#include <string>

#include "check.hpp"
#include "server/pace.hpp"

namespace gs = ge::server;

TEST(a_frame_on_time_neither_warns_nor_skips) {
  const gs::PaceCheck p = gs::pace_check(0.005, 0.0);
  CHECK(p.hitch_ms == 0);
  CHECK(p.skip_s == 0);
  CHECK(gs::pace_check(0.0, -0.002).hitch_ms == 0);  // the first frame, early
}

TEST(a_gap_past_half_a_second_warns_with_its_whole_milliseconds) {
  CHECK(gs::pace_check(0.5, 0.495).hitch_ms == 0);  // the threshold itself is not a hitch
  CHECK(gs::pace_check(0.75, 0.745).hitch_ms == 750);
  CHECK(gs::pace_check(1.2349, 1.23).hitch_ms == 1234);  // rounded down
  CHECK(gs::hitch_line(1234) == "Hitch warning: 1234 msec frame time");
}

TEST(late_up_to_five_seconds_is_run_again_and_beyond_it_is_skipped) {
  CHECK(gs::pace_check(4.0, 4.0).skip_s == 0);
  CHECK(gs::pace_check(5.0, 5.0).skip_s == 0);
  const gs::PaceCheck p = gs::pace_check(12.0, 12.0);
  CHECK(p.hitch_ms == 12000);
  CHECK(p.skip_s == 7.0);  // the start moves 7 s on: 5 s of frames are run to catch up
}

TEST(catching_up_runs_frames_back_to_back_without_a_second_warning) {
  // The frames that follow a stall begin moments apart though each is still late.
  const gs::PaceCheck p = gs::pace_check(0.0001, 4.9);
  CHECK(p.hitch_ms == 0);
  CHECK(p.skip_s == 0);
}
