// The timedemo's clock, its line and its setting (timedemo.hpp).
//
// ge:summary Timedemo's frame count and clock, its result line and the timedemo cvar
// ge:keywords timedemo benchmark frame-rate fps frames seconds
// ge:skill replay perf
// ge:test tests/replay_timedemo_test.cpp
#include "replay/timedemo.hpp"

#include "core/num_text.hpp"

namespace ge::replay {

void TimeDemo::start(bool on) {
  armed_ = on;
  started_ = false;
  start_us_ = 0;
  frames_ = 0;
}

void TimeDemo::frame(int64_t now_us) {
  if (!armed_) return;
  if (!started_) {  // the first frame after loading starts the clock and is not counted
    started_ = true;
    start_us_ = now_us;
    return;
  }
  frames_++;
}

bool TimeDemo::finish(int64_t now_us, TimeDemoResult& out) {
  const bool timed = armed_ && started_ && frames_ > 0;
  if (timed) {
    out.frames = frames_;
    const int64_t span = now_us > start_us_ ? now_us - start_us_ : 0;
    out.seconds = static_cast<double>(span) / 1e6;
    out.fps = out.seconds > 0 ? static_cast<double>(frames_) / out.seconds : 0;
  }
  start(false);
  return timed;
}

std::string timedemo_line(const TimeDemoResult& r) {
  return std::to_string(r.frames) + " frames, " + core::num::to_fixed(r.seconds, 1) +
         " seconds: " + core::num::to_fixed(r.fps, 1) + " fps";
}

void add_timedemo_cvar(console::Cvars& cvars, bool& on, uint32_t extra) {
  cvars.bind(
      {.name = "timedemo",
       .fallback = "0",
       .flags = extra,
       .help = "Play the next recording as fast as frames can be drawn, then say the frame "
               "rate.",
       .kind = console::CvarKind::boolean,
       .values = "0: recordings play in real time (the default); 1: timed, every frame drawn",
       .related = "timescale"},
      &on);
}

}  // namespace ge::replay
