// What lasts in the level as it reaches the ear: fires, machines, moving doors, thrown rockets and
// held guns, each heard as far off as the game has it.
//
//   RtcwLoopsHeard heard;
//   rtcw_hear_loops(heard, loops, eye);      // once a snapshot, everything that sounds in it
//   for (const RtcwLoopHeard& l : heard.seats)
//     if (l.sound != 0) ...                  // one voice a recording, from its own seat
//
// A loop is as loud as it gets within 80 units, dies out evenly from there and is gone at 1330; a
// level's speaker may name a reach of its own, which stretches both alike. At its loudest it
// stands under a sound that is over at once (`kRtcwLoopLoudest`).
//
// Dozens of fires burn within that reach, more than there are voices, but few recordings. Things
// that sound alike are therefore ONE voice: as loud as they are together, from where they are
// heard on the whole. It keeps its seat for as long as one of them is heard, so the playback only
// follows it.
//
// ge:summary Return to Castle Wolfenstein's looping sounds: how far they carry, one voice a sound
// ge:keywords rtcw rtcw_loops_heard looping-sound loop reach range fall-off attenuation speaker
// ge:keywords fire machine flamethrower merged-loops loudness hum
// ge:skill audio shooter
// ge:test tests/rtcw_loops_heard_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

inline constexpr float kRtcwLoopReach = 1250;           // units it takes to die out
inline constexpr float kRtcwLoopFull = 0.064F;          // of its reach, within which it is full
inline constexpr float kRtcwLoopLoudest = 90.0F / 127;  // beside a sound heard once
inline constexpr size_t kRtcwLoopSeats = 24;            // recordings at once

struct RtcwLoop {
  int32_t sound = 0;  // the recording's number
  ge::shooter::Vec3f at{};
  float volume = 1;
  float reach = kRtcwLoopReach;
};

struct RtcwLoopHeard {
  int32_t sound = 0;  // 0: a free seat
  float volume = 0;   // at the ear: the distance is in it
  ge::shooter::Vec3f at{};
};

struct RtcwLoopsHeard {
  std::array<RtcwLoopHeard, kRtcwLoopSeats> seats{};
};

// How much of a loop is left `distance` units off, 0..kRtcwLoopLoudest.
float rtcw_loop_left(float distance, float reach = kRtcwLoopReach);

void rtcw_hear_loops(RtcwLoopsHeard& heard, std::span<const RtcwLoop> loops,
                     const ge::shooter::Vec3f& eye);

}  // namespace shooters_edge::client
