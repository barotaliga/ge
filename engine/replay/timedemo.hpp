// TIMEDEMO: a recording played as fast as the frames can be drawn, to measure the frame rate, for
// every game on the engine. With `timedemo 1` set when a recording starts playing, each drawn frame
// shows the recording's next frame instead of the wall clock's share of it, so the run draws every
// frame of the recording however fast or slow the machine is, and two machines draw the same
// frames. When the recording ends the console says "<frames> frames, <seconds> seconds: <fps> fps".
//
// The clock starts at the first frame drawn after the recording loads (loading is not timed) and
// that frame is not counted; every frame after it is. The setting is read when a recording starts:
// changing it halfway through changes nothing until the next one.
//
//   bool timedemo = false;  add_timedemo_cvar(cvars, timedemo);   // once, the game's cvars
//   a recording starts:     td.start(timedemo);
//   each drawn frame:       td.frame(now_us); if (td.active()) step the playback one recorded frame
//   it ends:                TimeDemoResult r; if (td.finish(now_us, r)) print(timedemo_line(r));
//
// A game's own spelling of the setting is a synonym in its layer.
//
// ge:summary Timedemo: a recording drawn frame by frame as fast as it can be, then frames and fps
// ge:keywords timedemo benchmark frame-rate fps demo recording playback measure frames-per-second
// ge:keywords add_timedemo_cvar timedemo_line
// ge:skill replay perf
// ge:test tests/replay_timedemo_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "console/cvar.hpp"

namespace ge::replay {

struct TimeDemoResult {
  int64_t frames = 0;  // frames counted (the first, which starts the clock, is not)
  double seconds = 0;  // from the first frame to the end
  double fps = 0;      // frames / seconds; 0 when no time passed
};

class TimeDemo {
 public:
  // A recording starts playing: timed when `on` (the `timedemo` setting at this moment).
  void start(bool on);
  // While true, each drawn frame steps the playback by one recorded frame, not by the wall clock.
  bool active() const { return armed_; }
  // A frame was drawn at `now_us` (a steady clock's microseconds).
  void frame(int64_t now_us);
  // The recording ended at `now_us`: true and the result when it was timed and drew at least one
  // frame; the timing is off after either way.
  bool finish(int64_t now_us, TimeDemoResult& out);

 private:
  bool armed_ = false;
  bool started_ = false;
  int64_t start_us_ = 0;
  int64_t frames_ = 0;
};

// "636 frames, 3.2 seconds: 198.8 fps".
std::string timedemo_line(const TimeDemoResult& r);

// The `timedemo` setting (0 or 1, not saved), bound to `on`, with `extra` flags beside.
void add_timedemo_cvar(console::Cvars& cvars, bool& on, uint32_t extra = 0);

}  // namespace ge::replay
