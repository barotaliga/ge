// WHAT DRAWN EFFECTS TELL THE PLAYBACK of a Return to Castle Wolfenstein level: a brick that lands,
// a spirit that cries and one that reaches the player are only known where they are drawn, but are
// heard, and darken the view, where the snapshots are read. One side tells, the other takes:
//
//   rtcw_effects_told().sounds.push_back({"sound/world/block.wav", {x, y, z}});   // as it is drawn
//   RtcwEffectsTold told = rtcw_take_effects_told();                         // the next snapshot
//
// A sound is told once and taken once. A HUM goes on for as long as its cause is told of again:
// the list is the last drawn frame's (`hums_ms`), and an old one is a level no longer drawn.
//
// What an effect does to a body is told too (`hurts`): in the campaign the game's rules hear of it
// as this client's words, and do the harm.
//
// ge:summary Sounds, hums and darkness of drawn effects, told to the playback that starts them
// ge:keywords rtcw return-to-castle-wolfenstein effect-sound hum loop bounce spirit view-dark
// ge:keywords cld spirit-harm debris-harm rtcw_effects_told rtcw_take_effects_told client
// ge:skill render audio
// ge:test tests/rtcw_effect_told_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace shooters_edge::client {

struct RtcwEffectSound {
  const char* name = nullptr;  // a file or a named sound; text that outlives the program's run
  std::array<float, 3> at{};
  int32_t entity = -1;  // whose it is; -1: the place's alone
};

struct RtcwEffectHum {
  const char* name = nullptr;  // a file
  std::array<float, 3> at{};
  int32_t cause = 0;  // another for each thing that hums, the same from frame to frame
  float loud = 1;     // 0 .. 1
};

// The numbers the rules know them by.
enum class RtcwEffectBlow : uint8_t { kStone = 1, kSpirit };

struct RtcwEffectHurt {
  int32_t whom = 0, by = 0;  // entities
  RtcwEffectBlow what = RtcwEffectBlow::kStone;
};

struct RtcwEffectsTold {
  static constexpr size_t kMostSounds = 32;  // the oldest go first
  std::vector<RtcwEffectSound> sounds;
  std::vector<RtcwEffectHurt> hurts;
  std::vector<RtcwEffectHum> hums;
  int32_t hums_ms = 0;
  int32_t dark_ms = -1;  // when a ghost last reached the player; -1: none since last taken

  void hear(const RtcwEffectSound& sound);
  void hurt(const RtcwEffectHurt& hurt);  // past `kMostSounds` it is not told
};

RtcwEffectsTold& rtcw_effects_told();
// What was told since it was last taken; the hums stay for the next taker.
RtcwEffectsTold rtcw_take_effects_told();

}  // namespace shooters_edge::client
