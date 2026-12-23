// What lasts in a level as it reaches the ear (shooters_edge/rtcw/client/rtcw_loops_heard.cpp): how
// loud a loop is at each distance, and many that sound alike as one voice in a seat of its own.
//
// ge:summary Loops die out where the game has them die out, and those alike are one voice
// ge:keywords rtcw rtcw_loops_heard looping-sound reach fall-off merged-loops seat test
// ge:skill testing
#include "shooters_edge/rtcw/client/rtcw_loops_heard.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

namespace cl = shooters_edge::client;

const cl::RtcwLoopHeard* seat_of(const cl::RtcwLoopsHeard& h, int32_t sound) {
  for (const cl::RtcwLoopHeard& s : h.seats)
    if (s.sound == sound) return &s;
  return nullptr;
}

bool near(float a, float b) { return std::abs(a - b) < 0.012F; }

TEST(rtcw_a_loop_is_as_loud_at_each_distance_as_the_game_has_it) {
  // Measured off the game's own mix: each ear's level of 45, a fire straight ahead.
  struct Row {
    float distance, level;
  };
  constexpr Row kRows[] = {{59, 45},  {150, 42}, {300, 37}, {400, 33}, {500, 29},
                           {700, 22}, {900, 15}, {1100, 8}, {1330, 0}, {1400, 0}};
  for (const Row& r : kRows) {
    const float left = cl::rtcw_loop_left(r.distance) / cl::kRtcwLoopLoudest;
    CHECK_MSG(std::abs(left * 45 - r.level) <= 1, std::to_string(r.distance));
  }
  // A speaker's own reach stretches it all alike.
  CHECK(cl::rtcw_loop_left(30, 512) == cl::kRtcwLoopLoudest);
  CHECK(cl::rtcw_loop_left(545, 512) == 0 && cl::rtcw_loop_left(540, 512) > 0);
}

TEST(rtcw_fires_that_sound_alike_are_one_voice_as_loud_as_all) {
  const ge::shooter::Vec3f eye{100, 50, 40};
  std::vector<cl::RtcwLoop> loops;
  for (int n = 0; n < 40; ++n) loops.push_back({.sound = 5, .at = {100, 250, 40}, .volume = 0.1F});
  loops.push_back({.sound = 5, .at = {100, -150, 40}, .volume = 4});
  loops.push_back({.sound = 6, .at = {400, 50, 40}});
  loops.push_back({.sound = 7, .at = {4000, 50, 40}});
  cl::RtcwLoopsHeard h;
  cl::rtcw_hear_loops(h, loops, eye);
  const cl::RtcwLoopHeard *fires = seat_of(h, 5), *mill = seat_of(h, 6);
  CHECK(fires != nullptr && mill != nullptr && seat_of(h, 7) == nullptr);
  if (fires == nullptr || mill == nullptr) return;
  CHECK(near(fires->volume, 8 * cl::rtcw_loop_left(200)));
  // As much on one side as on the other: from neither.
  CHECK(std::abs(fires->at.y - eye.y) < 1 && std::abs(fires->at.x - eye.x) < 1);
  CHECK(mill->at.x - eye.x > 999 && near(mill->volume, cl::rtcw_loop_left(300)));
}

TEST(rtcw_a_voice_keeps_its_seat_while_others_come_and_go) {
  const ge::shooter::Vec3f eye;
  const cl::RtcwLoop hiss{.sound = 9, .at = {50, 0, 0}, .volume = 0.2F};
  cl::RtcwLoopsHeard h;
  cl::rtcw_hear_loops(h, std::vector<cl::RtcwLoop>{{.sound = 3}, hiss}, eye);
  const cl::RtcwLoopHeard* was = seat_of(h, 9);
  cl::RtcwLoop loud = hiss;
  loud.volume = 1;
  cl::rtcw_hear_loops(h, std::vector<cl::RtcwLoop>{loud, {.sound = 4}}, eye);
  CHECK(was != nullptr && seat_of(h, 9) == was && near(was->volume, cl::kRtcwLoopLoudest));
  CHECK(seat_of(h, 3) == nullptr && seat_of(h, 4) != nullptr);
  cl::rtcw_hear_loops(h, {}, eye);
  CHECK(seat_of(h, 9) == nullptr && seat_of(h, 4) == nullptr);
  // More than there are seats: the loudest have them.
  std::vector<cl::RtcwLoop> many;
  for (int n = 1; n <= 40; ++n)
    many.push_back({.sound = n, .at = {}, .volume = 0.1F + float(n) * 0.01F});
  cl::rtcw_hear_loops(h, many, eye);
  CHECK(seat_of(h, 40) != nullptr && seat_of(h, 17) != nullptr && seat_of(h, 16) == nullptr);
}

}  // namespace
