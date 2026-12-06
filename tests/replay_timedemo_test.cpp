// engine/replay/timedemo.hpp: the first frame after loading starts the clock uncounted, every later
// frame counts, the result's line, a recording started with the setting off is never timed, and the
// setting is a boolean bound to the game's field.
//
// ge:summary Tests for the timedemo's frame count, clock, result line and cvar
// ge:keywords test timedemo fps frames seconds benchmark
// ge:skill testing replay
#include <string>

#include "check.hpp"
#include "console/cvar.hpp"
#include "replay/timedemo.hpp"

namespace gr = ge::replay;

TEST(a_timed_recording_counts_every_frame_after_the_first) {
  gr::TimeDemo td;
  td.start(true);
  CHECK(td.active());
  td.frame(1'000'000);  // the clock starts here, uncounted
  for (int i = 1; i <= 636; i++) td.frame(1'000'000 + i * 5'000);
  gr::TimeDemoResult r;
  CHECK(td.finish(1'000'000 + 3'180'000, r));
  CHECK(r.frames == 636);
  CHECK(r.seconds == 3.18);
  CHECK(gr::timedemo_line(r) == "636 frames, 3.2 seconds: 200.0 fps");
  CHECK(!td.active());
  CHECK(!td.finish(9'000'000, r));  // finished once: nothing more to say
}

TEST(a_recording_started_with_the_setting_off_is_not_timed) {
  gr::TimeDemo td;
  td.start(false);
  CHECK(!td.active());
  td.frame(0);
  td.frame(10'000);
  gr::TimeDemoResult r;
  CHECK(!td.finish(20'000, r));
}

TEST(a_recording_that_ends_on_its_first_frame_says_nothing) {
  gr::TimeDemo td;
  td.start(true);
  td.frame(0);
  gr::TimeDemoResult r;
  CHECK(!td.finish(10'000, r));
  td.start(true);  // a second recording times afresh
  td.frame(100);
  td.frame(200);
  CHECK(td.finish(100, r) && r.frames == 1 && r.seconds == 0 && r.fps == 0);
}

TEST(the_timedemo_setting_is_a_boolean_on_the_games_field) {
  ge::console::Cvars cvars(true);
  bool on = false;
  gr::add_timedemo_cvar(cvars, on);
  CHECK(cvars.find("timedemo") != nullptr);
  cvars.set("timedemo", "1", ge::console::Source::local);
  CHECK(on);
  cvars.set("timedemo", "0", ge::console::Source::local);
  CHECK(!on);
}
