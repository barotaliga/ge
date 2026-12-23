// WHEN MADE FRAMES PAY (frame generation, docs/rendering.md § Frame generation): whether the
// window should show a frame made between every two the game draws, decided from the rates the
// player gets and not from what the maker should give. Arithmetic only: no clock, no GPU, no
// window. The host tells it each drawn frame (`DrawnFrame`) and asks for the next one's answer.
//
// WHAT IT WEIGHS. A made frame costs a frame of lag, so it must raise the SHOWN rate by a quarter
// (`kMadeGain`) over the rate the game reaches alone. The display shows no more than its refresh:
// at 120 Hz a game drawing 100 frames a second alone gains a fifth at most, and is left alone.
//
// THE RATE ALONE is the mean over whole spans of a second (`kAloneSpan`), the first frames after a
// change left out (`kSettle`: the queue is still filling or draining, so they run slow and would
// make the game look slower than it is), as are hitches. `kAgree` spans in a row must say yes
// before the first frame is made: a turn into a new part of the map and the first moments after a
// load run slow for a few seconds, which is no reason to start. A pause starts that count again.
// The mean and not the median: at vsync a game that misses every third refresh has a median of
// one refresh.
//
// ONCE MAKING it counts what was shown. Below `kKeepGain` over the rate alone it stops, and waits
// longer before each new try (`kFirstWait`, doubled up to `kLongestWait`). The rate alone is kept
// up to date without stopping where the GPU holds the frames back: a drawn frame's interval less
// the maker's time. Where the display holds them back that says nothing, so there it draws alone
// for a moment: soon after it started (`kFirstLook`), so a start on a slow stretch is taken back
// within seconds, then less and less often (the time doubled each time the answer stays yes).
//
// ge:summary When frame generation pays: made frames only where the shown rate rises by a quarter
// ge:keywords frame-generation made-frames madeframes frame_gen shown-rate drawn-rate refresh vsync
// ge:keywords vid_framegen decision margin hysteresis probe drawnframe take_line
// ge:skill render platform
// ge:test tests/loop_made_frames_test.cpp
#pragma once

#include <algorithm>
#include <string>

#include "core/num_text.hpp"

namespace ge::loop {

inline constexpr double kMadeGain = 1.25;    // the shown rate over the rate alone, to start
inline constexpr double kKeepGain = 1.15;    // the same, to go on
inline constexpr int kSettle = 20;           // drawn frames left out after a change
inline constexpr double kAloneSpan = 1.0;    // seconds of drawn frames a rate is read over
inline constexpr double kFirstWait = 10;     // seconds before another try after one that failed
inline constexpr double kLongestWait = 160;  // the longest that wait grows
inline constexpr int kAgree = 5;             // spans in a row that must say yes to start
inline constexpr double kFirstLook = 5;      // seconds of making at the refresh before a look alone
inline constexpr double kLongestLook = 240;  // the longest that grows
inline constexpr double kProven = 30;        // seconds of making that paid: the wait starts over
inline constexpr double kPause = 0.25;    // a longer frame is a load or a pause: the span restarts
inline constexpr double kLineEvery = 10;  // seconds between two reports in the log

struct DrawnFrame {
  double seconds = 0;     // since the last drawn frame
  bool made = false;      // a made frame was shown before this one
  double maker_ms = 0;    // the maker's GPU time for a frame; 0 or NaN: not known yet
  double refresh_hz = 0;  // the display's; 0: not known, or the window does not wait for it
};

// The rate the window would show with made frames, from the time a frame takes alone.
inline double shown_with_made(double alone_s, double maker_ms, double refresh_hz) {
  if (!(alone_s > 0)) return 0;
  const double maker_s = maker_ms > 0 ? maker_ms / 1000 : 0;
  const double shown = 2 / (alone_s + maker_s);
  return refresh_hz > 0 ? std::min(shown, refresh_hz) : shown;
}
inline bool made_frames_pay(double alone_s, double maker_ms, double refresh_hz) {
  return alone_s > 0 && shown_with_made(alone_s, maker_ms, refresh_hz) * alone_s >= kMadeGain;
}

class MadeFrames {
 public:
  // Made frames wherever they can be shown, paying or not: for tests, pictures and comparing
  // makers.
  bool always = false;

  // One drawn frame told; whether the next one should have a made frame before it.
  bool next(const DrawnFrame& f) {
    if (f.maker_ms > 0) maker_ms_ = f.maker_ms;
    refresh_hz_ = f.refresh_hz;
    if (always) making_ = true;
    if (!(f.seconds > 0) || f.seconds > kPause) {
      restart_span();
      agreed_ = 0;
      return making_;
    }
    count_for_line(f);
    wait_ = std::max(0.0, wait_ - f.seconds);
    if (always) return true;
    if (settle_ > 0) {
      --settle_;
      return making_;
    }
    // A hitch: neither rate should answer for it.
    if (frames_ >= 10 && f.seconds > 4 * span_ / frames_) return making_;
    span_ += f.seconds;
    ++frames_;
    if (f.made) ++made_;
    if (span_ >= kAloneSpan) {
      making_ ? judge_making() : judge_alone();
      frames_ = made_ = 0;
      span_ = 0;
    }
    return making_;
  }

  bool making() const { return making_; }
  double alone_s() const {
    return alone_s_;
  }  // the time a frame takes alone; 0 before one is known

  // The window's log line when there is one to print (the answer changed, or `kLineEvery` seconds
  // of drawn frames passed), else empty.
  std::string take_line() {
    if (line_s_ <= 0 || (said_ == making_ && line_s_ < kLineEvery)) return {};
    const auto n = [](double v) { return core::num::to_fixed(v, 1); };
    std::string line =
        std::string("framegen: ") + (making_ ? "making frames" : "not making frames") + "; " +
        n((line_frames_ + line_made_) / line_s_) + " shown a second (" + n(line_frames_ / line_s_) +
        " drawn, " + n(line_made_ / line_s_) + " made), the display " +
        (refresh_hz_ > 0 ? n(refresh_hz_) + " Hz" : std::string("unlimited"));
    if (alone_s_ > 0) line += ", the game alone " + n(1 / alone_s_);
    said_ = making_;
    line_s_ = line_frames_ = line_made_ = 0;
    return line;
  }

 private:
  void restart_span() {
    frames_ = made_ = 0;
    span_ = 0;
    settle_ = kSettle;
  }
  void turn(bool on) {
    making_ = on;
    agreed_ = 0;
    making_s_ = 0;
    restart_span();
  }

  void judge_alone() {
    alone_s_ = span_ / frames_;
    const bool looked = looking_;
    looking_ = false;
    if (wait_ > 0 || !made_frames_pay(alone_s_, maker_ms_, refresh_hz_)) {
      agreed_ = 0;
      if (looked) back_off();  // it had started for nothing
      return;
    }
    // A look alone in the middle of making needs one span: the answer was yes before it.
    if (++agreed_ < kAgree && !looked) return;
    look_after_ = looked ? std::min(look_after_ * 2, kLongestLook) : kFirstLook;
    turn(true);
  }

  void back_off() {
    wait_ = next_wait_;
    next_wait_ = std::min(next_wait_ * 2, kLongestWait);
  }

  void judge_making() {
    if (made_ == 0) return;  // the window made none (a cut, a menu): nothing to judge
    making_s_ += span_;
    const double interval = span_ / frames_;
    const bool held_by_display = refresh_hz_ > 0 && interval < 1.05 * 2 / refresh_hz_;
    if (!held_by_display && maker_ms_ > 0)
      alone_s_ = std::max(interval - maker_ms_ / 1000, 0.25 * interval);
    const double shown = (frames_ + made_) / span_;
    if (shown * alone_s_ < kKeepGain) {
      back_off();
      turn(false);
      return;
    }
    if (making_s_ >= kProven) next_wait_ = kFirstWait;  // it has paid for a while
    if (held_by_display && making_s_ >= look_after_) {
      looking_ = true;
      turn(false);
    }
  }

  void count_for_line(const DrawnFrame& f) {
    line_s_ += f.seconds;
    line_frames_ += 1;
    if (f.made) line_made_ += 1;
  }

  bool making_ = false;
  bool looking_ = false;  // drawing alone for a moment, to read the rate alone again
  double maker_ms_ = 0, refresh_hz_ = 0;
  double alone_s_ = 0;
  int settle_ = kSettle, frames_ = 0, made_ = 0, agreed_ = 0;
  double span_ = 0;
  double wait_ = 0, next_wait_ = kFirstWait;
  double making_s_ = 0, look_after_ = kFirstLook;
  bool said_ = false;
  double line_s_ = 0, line_frames_ = 0, line_made_ = 0;
};

}  // namespace ge::loop
