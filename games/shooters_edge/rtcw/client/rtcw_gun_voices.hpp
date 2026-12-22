// WHAT GUNS SOUND LIKE WHILE THEY ARE HELD AND FIRED, beside the events' own sounds
// (rtcw_event_sounds.hpp): the flamethrower's hiss, jet and roar, a burning zombie's crackle, a
// fire trap's roar, the venom's barrels winding up and down, and the tesla's zaps.
//
//   step_rtcw_gun_voices(voices, entities, now_ms, dice);   // once a snapshot, guns by the
//   for (const RtcwGunLoop& l : voices.loops) ...           //   campaign's numbers
//   for (const RtcwGunCue& c : voices.cues) ...
//
// - **The hiss** is there as long as the gun is held, quiet, and loud while a burning one swings.
// - **The roar** is the fire's own, out along the stream, and lasts a moment after the last lick.
// - Loops come sorted by what they are, so a slot of the mixer keeps its file from frame to frame.
//
// ge:summary The held guns' lasting sounds: flamethrower hiss, jet and roar, venom spin, tesla zap
// ge:keywords rtcw rtcw_gun_voices flamethrower hiss jet roar crackle venom spin-up spin-down
// ge:keywords tesla zap loop weapon-sound
// ge:skill audio shooter
// ge:test tests/rtcw_gun_voices_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

inline constexpr size_t kRtcwGunLoops = 16;  // at most, at once

struct RtcwGunLoop {
  int32_t entity = 0;     // whose
  std::string_view file;
  std::array<float, 3> at{};
  float volume = 1;
};

struct RtcwGunCue {
  std::string_view name;  // a file, or a named sound
  int32_t entity = 0;     // whose weapon it is, on its weapon channel; -1: only at its place
  std::array<float, 3> at{};
};

struct RtcwGunVoices {
  struct Holder {
    int32_t entity = 0;
    int32_t burned_ms = -1;  // when its fire last burnt
    int32_t zaps_ms = 0;     // the next zap
    bool spins = false;
    std::array<float, 3> way{};
    std::array<float, 3> fire{};  // where its fire is heard
  };
  std::vector<Holder> holders;
  std::vector<RtcwGunLoop> loops;
  // The loops by the seat each is played from: one keeps its seat, and one whose loudness changes
  // moves to a fresh one, because a player reads the loudness where a loop starts. No file: free.
  std::array<RtcwGunLoop, kRtcwGunLoops> seats{};
  std::vector<RtcwGunCue> cues;
};

// One thing with a gun or that burns, where it is in this frame.
struct RtcwGunHolder {
  const ge::classic::RtcwEntityState* told = nullptr;
  int32_t weapon = 0;         // by the campaign's numbers
  std::array<float, 3> at{};  // its eye, or the nozzle
  std::array<float, 3> angles{};
  bool body = false;
};

void step_rtcw_gun_voices(RtcwGunVoices& voices, std::span<const RtcwGunHolder> who, int32_t now_ms,
                          ge::core::Rng& dice);

}  // namespace shooters_edge::client
