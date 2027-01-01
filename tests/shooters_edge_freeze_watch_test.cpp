// games/shooters_edge/client/window/freeze_watch.hpp: a long frame in a level leaves one line that
// says what it waited for, what was drawn first in it and when fire was pressed; no other frame
// does.
//
// ge:summary Test for FreezeWatch: the line of a long frame, and the frames that leave none
// ge:keywords test freeze stall long-frame freeze-watch
// ge:skill debug testing
#include <string>

#include "check.hpp"
#include "shooters_edge/client/window/freeze_watch.hpp"

namespace {

using shooters_edge::client::FreezeFacts;
using shooters_edge::client::FreezeWatch;

constexpr double kStep = 1.0 / 60;

FreezeFacts level(double s = kStep) { return {.frame_s = s, .in_level = true, .mouse_held = true}; }

void settle(FreezeWatch& w) {
  for (int i = 0; i < 5; ++i) {
    w.pass("bsp");
    CHECK(w.frame(level()).empty());
  }
}

bool has(const std::string& line, const char* words) {
  return line.find(words) != std::string::npos;
}

}  // namespace

TEST(a_long_frame_after_a_shot_says_what_it_waited_for) {
  FreezeWatch w;
  settle(w);
  FreezeFacts f = level();
  f.fire = true;
  CHECK(w.frame(f).empty());  // the press is read; its frame draws the shot
  w.pass("bsp");
  w.pass("particles.sim");
  CHECK(w.frame(f).empty());
  w.acquired(1005, true);
  f.frame_s = 1.02;
  f.events = 7;
  const std::string line = w.frame(f);
  CHECK_MSG(has(line, "froze for 1.02 s"), line);
  CHECK_MSG(
      has(line, "1.01 s waiting for the screen") || has(line, "1.00 s waiting for the screen"),
      line);
  CHECK_MSG(has(line, "Fire was pressed just before"), line);
  CHECK_MSG(has(line, "first time: particles.sim."), line);
  CHECK_MSG(has(line, "waited: 7."), line);
  CHECK_MSG(!has(line, "gave none") && !has(line, "focus") && !has(line, "graphics card"), line);
  f.frame_s = kStep;
  CHECK(w.frame(f).empty());  // said once
}

TEST(a_screen_that_gave_no_picture_and_a_lost_focus_are_told) {
  FreezeWatch w;
  settle(w);
  w.acquired(1000, false);
  FreezeFacts f = level(1.01);
  f.focused = false;
  const std::string line = w.frame(f);
  CHECK_MSG(has(line, "The screen gave none."), line);
  CHECK_MSG(has(line, "The focus was lost."), line);
  CHECK_MSG(!has(line, "Fire"), line);
}

TEST(no_line_while_a_level_loads_or_has_just_come) {
  FreezeWatch w;
  FreezeFacts loading = level(2);
  loading.in_level = false;
  CHECK(w.frame(loading).empty());
  CHECK(w.frame(level(2)).empty());  // its first frames
  settle(w);
  CHECK(!w.frame(level(2)).empty());
}

TEST(a_machine_that_is_always_slow_is_told_a_few_times) {
  FreezeWatch w;
  settle(w);
  int lines = 0;
  for (int i = 0; i < 100; ++i) lines += w.frame(level(0.5)).empty() ? 0 : 1;
  CHECK(lines == FreezeWatch::kMostLines);
}

TEST(the_line_tells_a_moving_mouse_from_a_still_one) {
  FreezeWatch w;
  settle(w);
  FreezeFacts f = level();
  f.mouse_moved = true;
  CHECK(w.frame(f).empty());
  f.frame_s = 1;
  CHECK(has(w.frame(f), "The mouse was moving."));
  for (int i = 0; i < 10; ++i) CHECK(w.frame(level()).empty());
  CHECK(has(w.frame(f), "The mouse was still."));  // what waited through it did not begin it
}

TEST(a_changing_screen_is_no_freeze) {
  FreezeWatch w;
  for (int i = 0; i < 5; ++i) w.frame(level());
  FreezeFacts f = level(1.5);
  f.screen_changing = true;
  CHECK(w.frame(f).empty());
  CHECK(!w.frame(level(1.5)).empty());
}
