// The window's pacing (engine/platform/pacing.hpp): the cvars bound, the precise wait,
// framestats. No window is opened.
//
// ge:summary Tests the window's pacing: the cvars, the precise wait, framestats' line
// ge:keywords test pacing cvars vid_vsync cl_maxfps wait_until_ns framestats vid_lowlatency
// ge:skill platform testing
#include "platform/pacing.hpp"

#include "check.hpp"
#include "console/console.hpp"

TEST(the_pacing_cvars_write_the_settings) {
  ge::console::Console con;
  ge::platform::Pacing p;
  ge::platform::add_pacing_cvars(con, p);
  con.execute("vid_vsync 0; cl_maxfps 250; cl_maxfps_hz 2; vid_framelatency 9; scr_showfps 2");
  CHECK(!p.settings.vsync);
  CHECK(p.settings.max_fps == 250);
  CHECK(p.settings.hz_mult == 2);
  CHECK(p.settings.latency == ge::loop::kMaxLatency);  // clamped
  CHECK(ge::platform::swap_images(p.settings) == 3);
  CHECK(p.show == 2);
  p.times.add(0.008);
  p.refresh = 120;
  p.cap = 240;
  const std::string line = ge::platform::pacing_text(p);
  CHECK(line.find("display 120.00 Hz") != std::string::npos);
  CHECK(line.find("cap 240.00 fps") != std::string::npos);
  CHECK(line.find("vsync off") != std::string::npos);
}

TEST(the_low_latency_mode_overrides_what_a_frame_reads_and_keeps_the_players_settings) {
  ge::console::Console con;
  ge::platform::Pacing p;
  ge::platform::add_pacing_cvars(con, p);
  con.execute("vid_framelatency 3; vid_vsync 1; vid_lowlatency 1");
  ge::loop::PaceSettings s = ge::loop::in_force(p.settings);
  CHECK(s.latency == 1 && s.late_start && s.vsync);
  CHECK(p.settings.latency == 3);                     // the player's own, kept
  CHECK(ge::platform::swap_images(p.settings) == 2);  // one in flight needs no third image
  p.refresh = 60;
  CHECK(ge::platform::late_start_on(p));
  con.execute("vid_lowlatency 2");
  s = ge::loop::in_force(p.settings);
  CHECK(!s.vsync && !s.late_start && s.latency == 1);
  CHECK(ge::loop::cap_hz(s, 144) == 144 * ge::loop::kLowLatencyCap);
  con.execute("cl_maxfps_hz 0.5");  // the player's lower cap stands
  CHECK(ge::loop::cap_hz(ge::loop::in_force(p.settings), 144) == 72);
  CHECK(ge::platform::pacing_text(p).find("lowlatency 2") != std::string::npos);
  con.execute("vid_lowlatency 0");
  s = ge::loop::in_force(p.settings);
  CHECK(s.latency == 3 && s.vsync && !s.late_start);
}

TEST(a_display_of_120_hz_or_more_gets_three_swap_images) {
  using ge::platform::swap_images_at;
  CHECK(swap_images_at(2, 60) == 2);
  CHECK(swap_images_at(3, 60) == 3);
  CHECK(swap_images_at(1, 0) == 2);  // clamped; an unknown refresh keeps what was asked
  CHECK(swap_images_at(2, 120) == 3);
  CHECK(swap_images_at(2, 119.88) == 3);
  CHECK(swap_images_at(2, 100) == 2);
}

TEST(the_wait_lands_on_its_deadline) {
  for (int i = 0; i < 5; i++) {
    const uint64_t at = ge::platform::now_ns() + 2'000'000;  // 2 ms on
    ge::platform::wait_until_ns(at);
    const uint64_t now = ge::platform::now_ns();
    CHECK(now >= at);
    // Never early. How late is the OS's: a virtual Mac runner oversleeps every wait by more than
    // 1.5 ms, so this bounds only a gross fault (a wait of the wrong unit, a missed deadline).
    CHECK(now - at < 20'000'000);
  }
  const uint64_t before = ge::platform::now_ns();
  ge::platform::wait_until_ns(before - 1);  // past: at once
  CHECK(ge::platform::now_ns() - before < 20'000'000);
}

TEST(a_frame_costs_its_cpu_time_and_its_gpu_span) {
  ge::platform::Pacing p;
  // Eight frames: 2 ms of CPU and 5 ms of GPU each, one with 6 ms of GPU; nothing waited on.
  for (int i = 0; i < 8; i++)
    ge::platform::frame_cost(p, 2'000'000, i == 3 ? 6'000'000 : 5'000'000);
  CHECK(p.phase.count == ge::loop::VsyncPhase::kCosts);
  CHECK(p.phase.worst() == 8'000'000);  // the dearest: 2 + 6 ms
  // A frame with neither measured is not counted.
  ge::platform::frame_cost(p, 0, 0);
  CHECK(p.phase.worst() == 8'000'000);
  // At 60 Hz a refresh at 0, and 1 ms spare: the frame starts 9 ms before the next refresh.
  p.phase.blank(1);
  const int64_t period = 16'666'667;
  CHECK(p.phase.start_at(2'000'000, period, 1'000'000) == 1 + period - 9'000'000);
}
