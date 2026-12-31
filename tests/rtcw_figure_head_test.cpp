// Return to Castle Wolfenstein's face over time: a silent head's long holds, a talking head's
// mouth frames (shut now and then, wider for the creatures), the hurry when talk starts, the
// blink and its next time, and a dead face.
//
// ge:summary Tests a Return to Castle Wolfenstein character's talking head frames and blink
// ge:keywords rtcw head talk mouth blink voice emotion dead
// ge:skill classic testing
// test-links: ge_classic
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_head.hpp"

namespace {

namespace cl = ge::classic;

// The game's random numbers, as a list played in order.
std::function<int32_t()> numbers(std::vector<int32_t> list) {
  auto at = std::make_shared<size_t>(0);
  return [list = std::move(list), at]() { return list[(*at)++ % list.size()]; };
}

bool near(float a, float b) { return a - b < 1e-5f && b - a < 1e-5f; }

}  // namespace

TEST(a_silent_head_holds_its_closed_mouth_and_blinks) {
  cl::RtcwHeadClock c;
  // Row 0, then a hold of 1000 + 500.
  cl::RtcwHeadNow at = cl::step_rtcw_head(c, {.now = 10}, numbers({0, 500}));
  CHECK(at.frames.to == 0 && c.frame_ms == 1500);
  CHECK(at.blink);  // the first blink is due at once
  // The eyes stay shut 100 ms, then the next blink is drawn: 4.5 s on, less a second.
  at = cl::step_rtcw_head(c, {.now = 150}, numbers({0x7fff}));
  CHECK(at.blink && c.blink_ms == 150 + 500 + 4000 - 1000);
  at = cl::step_rtcw_head(c, {.now = 200}, numbers({0}));
  CHECK(!at.blink);
}

TEST(a_talking_head_takes_a_row_and_a_mouth_frame_sometimes_pulled_shut) {
  cl::RtcwHeadClock c;
  c.blink_ms = 100000;
  // Loudest voice: mouth 6. Row 1; a shut mouth (0 mod 5) pulled 3 frames; held 80 + 39.
  const cl::RtcwHeadNow at =
      cl::step_rtcw_head(c, {.now = 10, .voice = 255}, numbers({1, 5, 3, 39}));
  CHECK(at.frames.to == 8 + 3 && at.frames.from == 0);
  CHECK(c.frame_ms == 10 + 80 + 39);
  CHECK(near(at.frames.part, 10.0f / 129.0f));
}

TEST(a_wide_mouth_opens_a_fifth_wider_and_is_never_pulled_shut) {
  cl::RtcwHeadClock c;
  c.blink_ms = 100000;
  const cl::RtcwHeadNow at =
      cl::step_rtcw_head(c, {.now = 10, .voice = 255, .wide_mouth = true}, numbers({0, 0}));
  CHECK(at.frames.to == 7);  // 6 * 1.2, at most the row's last
}

TEST(talk_after_a_silence_starts_within_30_ms) {
  cl::RtcwHeadClock c;
  c.blink_ms = 100000;
  cl::step_rtcw_head(c, {.now = 10}, numbers({0, 500}));  // silent until 1500
  cl::step_rtcw_head(c, {.now = 100, .voice = 255}, numbers({0}));
  CHECK(c.frame_ms == 130);
  const cl::RtcwHeadNow at = cl::step_rtcw_head(c, {.now = 131, .voice = 255}, numbers({0, 1, 0}));
  CHECK(at.frames.to == 6);  // the average of the two steps' mouths, row 0, not shut
}

TEST(a_dead_face_is_still_with_its_eyes_shut) {
  cl::RtcwHeadClock c;
  const cl::RtcwHeadNow at = cl::step_rtcw_head(c, {.now = 500, .dead = true}, numbers({0}));
  CHECK(at.blink && at.frames.from == 0 && at.frames.to == 0 && at.frames.part == 0);
}
