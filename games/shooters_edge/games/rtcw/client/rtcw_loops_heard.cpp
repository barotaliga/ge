// What lasts in the level as it reaches the ear (rtcw_loops_heard.hpp).
//
// ge:summary Loops that sound alike summed into one voice, its loudness and side as they add up
// ge:keywords rtcw rtcw_loops_heard merged-loops seat loudness fall-off
// ge:skill audio shooter
// ge:test tests/rtcw_loops_heard_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_loops_heard.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace shooters_edge::client {

namespace {

using ge::shooter::Vec3f;

constexpr float kSilent = 0.5F / 255;  // under the finest step a loop's loudness is told in

struct Sum {
  int32_t sound = 0;
  float volume = 0;
  Vec3f toward{};  // each one's direction by its loudness
};

// Where one voice is heard from the same side as all of `s` together, whichever way the listener
// turns: what of the plain direction is missing, one left and one right, is overhead.
Vec3f place_of(const Sum& s, const Vec3f& eye) {
  constexpr float kAway = 1000;
  const float x = s.toward.x / s.volume, y = s.toward.y / s.volume;
  const float up = std::sqrt(std::max(0.0F, 1 - x * x - y * y));
  return {eye.x + x * kAway, eye.y + y * kAway, eye.z + up * kAway};
}

}  // namespace

float rtcw_loop_left(float distance, float reach) {
  if (!(reach > 0)) return 0;
  const float past = std::max(0.0F, distance - reach * kRtcwLoopFull);
  return kRtcwLoopLoudest * std::max(0.0F, 1 - past / reach);
}

void rtcw_hear_loops(RtcwLoopsHeard& heard, std::span<const RtcwLoop> loops, const Vec3f& eye) {
  std::vector<Sum> sums;
  for (const RtcwLoop& l : loops) {
    const Vec3f way = l.at - eye;
    const float far = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
    const float volume = l.volume * rtcw_loop_left(far, l.reach);
    if (l.sound == 0 || !(volume > 0)) continue;
    auto at = std::ranges::find(sums, l.sound, &Sum::sound);
    if (at == sums.end()) at = sums.insert(at, Sum{l.sound, 0, {}});
    at->volume += volume;
    if (far > 0) at->toward = at->toward + way * (volume / far);
  }
  std::erase_if(sums, [](const Sum& s) { return s.volume < kSilent; });
  std::ranges::stable_sort(sums, std::ranges::greater{}, &Sum::volume);
  if (sums.size() > kRtcwLoopSeats) sums.resize(kRtcwLoopSeats);

  for (RtcwLoopHeard& seat : heard.seats)
    if (std::ranges::find(sums, seat.sound, &Sum::sound) == sums.end()) seat = {};
  for (const Sum& s : sums) {
    auto seat = std::ranges::find(heard.seats, s.sound, &RtcwLoopHeard::sound);
    if (seat == heard.seats.end()) seat = std::ranges::find(heard.seats, 0, &RtcwLoopHeard::sound);
    *seat = {.sound = s.sound, .volume = s.volume, .at = place_of(s, eye)};
  }
}

}  // namespace shooters_edge::client
