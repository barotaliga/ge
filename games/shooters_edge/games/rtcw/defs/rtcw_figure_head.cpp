// A character's talking head and blink over time (rtcw_figure_head.hpp).
//
// ge:summary Steps a Return to Castle Wolfenstein character's mouth frames and blink each frame
// ge:keywords rtcw head talk blink voice emotion step
// ge:skill classic morph
// ge:test tests/rtcw_figure_head_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_figure_head.hpp"

#include <algorithm>

namespace ge::classic {

namespace {

constexpr int32_t kRow = 8;    // mouth frames a row: closed, then wider
constexpr int32_t kRows = 2;   // emotions drawn among
constexpr int32_t kHappy = 1;  // never drawn for a silent head

// Whether `frame` is a closed mouth (the first of its row, counted from `first`).
bool closed_mouth(int32_t frame, int32_t first) { return (frame - first) % kRow == 0; }

void next_frame(RtcwHeadClock& c, const RtcwHeadStep& s, const std::function<int32_t()>& draw) {
  c.old_frame = c.frame;
  c.old_frame_ms = c.frame_ms;
  if (c.voice_sum != 0) {
    int32_t mouth = int32_t(float(c.voice_sum) / float(c.voice_steps));
    const int32_t row = draw() % kRows;
    bool shut = false;
    if (s.wide_mouth) {
      mouth = int32_t(double(float(mouth)) * 1.2);
    } else {
      const bool now_and_then = draw() % 5 == 0;
      shut = now_and_then && mouth < kRow - 1;
    }
    if (shut) mouth = std::max(0, mouth - draw() % (kRow / 2));
    mouth = std::min(mouth, kRow - 1);
    c.frame = row * kRow + mouth;
    c.frame_ms = s.now + 80 + draw() % 40;
  } else {
    int32_t row = 0;
    do {
      row = draw() % kRows;
    } while (row == kHappy);
    const bool was_open = !closed_mouth(c.frame, s.first);
    c.frame = s.first + row * kRow;
    if (was_open) {
      c.frame_ms = s.now + 150;
    } else {
      c.frame_ms = c.frame_ms + 1000 + draw() % 2000;
      if (c.frame_ms < s.now) c.frame_ms = s.now + 1000;
    }
  }
  c.voice_sum = 0;
  c.voice_steps = 0;
}

}  // namespace

RtcwHeadNow step_rtcw_head(RtcwHeadClock& c, const RtcwHeadStep& s,
                           const std::function<int32_t()>& draw) {
  RtcwHeadNow out;
  if (s.dead) {
    out.blink = true;
    return out;
  }
  const double wide = double(kRow - 1) * (double(float(s.voice)) / 256.0);
  int32_t mouth = int32_t(wide);
  if (double(mouth) > wide) --mouth;  // rounded down, below zero too
  c.voice_sum += mouth;
  ++c.voice_steps;
  // A head starting to talk after a silence is not kept waiting.
  if (c.frame_ms > s.now + 30 && c.voice_sum != 0 && closed_mouth(c.frame, s.first) &&
      closed_mouth(c.old_frame, s.first))
    c.frame_ms = s.now + 30;
  if (c.frame_ms < s.now) next_frame(c, s, draw);
  out.frames.from = c.old_frame;
  out.frames.to = c.frame;
  const int32_t span = c.frame_ms - c.old_frame_ms;
  out.frames.part = span != 0 ? float(s.now - c.old_frame_ms) / float(span) : 1.0f;

  if (c.blink_ms <= s.now) {
    out.blink = true;
    if (c.blink_ms <= s.now - s.blink_ms) {
      const float spread = float(draw() & 0x7fff) / float(0x7fff);
      c.blink_ms = int32_t(float(s.now + 500) + spread * 4000.0f);
      c.blink_ms = std::max(s.now, c.blink_ms - 1000);
    }
  }
  return out;
}

}  // namespace ge::classic
