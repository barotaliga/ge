// Tests: game speed (engine/loop/game_speed.hpp). timescale scales a frame's wall time after the
// stall clamp, so a fast game is never cut back to it; fixedtime hands every frame the same game
// time whatever the wall says, and wins over timescale; the run clock steps on the game's time and
// stops while paused; a server's wait is the step over the scale; the two settings are cheats
// bound to the struct, with sound words.
//
// ge:summary Tests: timescale and fixedtime: game seconds, the run clock's steps, the cvars
// ge:keywords test game-speed timescale fixedtime run-clock cheat
// ge:skill sim testing
#include "loop/game_speed.hpp"

#include <limits>
#include <string>

#include "check.hpp"
#include "console/cvar.hpp"
#include "console/words.hpp"

namespace gl = ge::loop;

TEST(timescale_scales_a_frame_after_the_stall_clamp) {
  gl::GameSpeed g;
  CHECK(gl::game_seconds(g, 0.1, 0.02) == 0.02);
  g.timescale = 0.25;
  CHECK(gl::game_seconds(g, 0.1, 0.02) == 0.005);
  g.timescale = 4;
  CHECK(gl::game_seconds(g, 0.1, 0.05) == 0.2);  // past the clamp's 0.1 of game time: kept
  CHECK(gl::game_seconds(g, 0.1, 3.0) == 0.4);   // a stall: clamped to 0.1 of the wall, then x4
  CHECK(gl::game_seconds(g, 0.1, -1.0) == 0);
  g.timescale = 0;  // unset or nonsense reads as real time
  CHECK(gl::scale(g) == 1);
  g.timescale = std::numeric_limits<double>::quiet_NaN();
  CHECK(gl::scale(g) == 1);
  g.timescale = 1e9;
  CHECK(gl::scale(g) == gl::kMaxTimescale);
}

TEST(fixedtime_hands_every_frame_the_same_game_time) {
  gl::GameSpeed g;
  g.fixed_ms = 10;
  g.timescale = 4;  // fixedtime wins
  CHECK(gl::game_seconds(g, 0.1, 0.001) == 0.01);
  CHECK(gl::game_seconds(g, 0.1, 5.0) == 0.01);
  gl::RunClock c = gl::create_run_clock(100);
  int steps = 0;
  for (int f = 0; f < 50; f++) steps += gl::frame(c, g, f % 2 == 0 ? 0.0001 : 0.5);
  CHECK_MSG(steps == 50, std::to_string(steps));  // one 100 Hz step a frame, whatever the wall
}

TEST(the_run_clock_steps_on_the_games_time) {
  gl::GameSpeed g;
  g.timescale = 2;
  gl::RunClock c = gl::create_run_clock(120);
  int steps = 0;
  for (int f = 0; f < 60; f++) steps += gl::frame(c, g, 1.0 / 60);
  CHECK_MSG(steps == 240, std::to_string(steps));  // a second of the wall, two of the game
  gl::pause(c);
  CHECK(gl::frame(c, g, 1.0) == 0);
  gl::resume(c);
  // At real speed the game clock and the plain one agree step for step.
  gl::RunClock a = gl::create_run_clock(120), b = gl::create_run_clock(120);
  const gl::GameSpeed real;
  for (int f = 0; f < 200; f++) {
    const double e = 0.003 + 0.0007 * (f % 13) + (f == 77 ? 0.5 : 0.0);
    CHECK(gl::frame(a, real, e) == gl::frame(b, e));
  }
  CHECK(a.acc == b.acc && a.dropped == b.dropped);
}

TEST(a_servers_wait_is_the_step_over_the_scale) {
  gl::GameSpeed g;
  CHECK(gl::wall_seconds(g, 0.05) == 0.05);
  g.timescale = 2;
  CHECK(gl::wall_seconds(g, 0.05) == 0.025);
  g.fixed_ms = 7;  // the frames are fixed already
  CHECK(gl::wall_seconds(g, 0.05) == 0.025);
}

TEST(the_settings_are_cheats_bound_to_the_struct) {
  ge::console::Cvars cv(true);
  gl::GameSpeed g;
  gl::add_game_speed_cvars(cv, g, ge::console::kServer);
  for (const char* name : {"timescale", "fixedtime"}) {
    const ge::console::Cvar* v = cv.find(name);
    CHECK_MSG(v != nullptr, name);
    if (v == nullptr) continue;
    CHECK((v->flags & ge::console::kCheat) != 0);
    CHECK_MSG(ge::console::words_fault(*v).empty(),
              std::string(name) + ": " + ge::console::words_fault(*v));
  }
  CHECK(cv.set("timescale", "3", ge::console::Source::local) == ge::console::SetResult::cheat);
  CHECK(g.timescale == 1);  // refused: cheats are off
  cv.set("sv_cheats", "1", ge::console::Source::local);
  cv.set("timescale", "0.5", ge::console::Source::local);
  cv.set("fixedtime", "20", ge::console::Source::local);
  CHECK(g.timescale == 0.5 && g.fixed_ms == 20);
}
