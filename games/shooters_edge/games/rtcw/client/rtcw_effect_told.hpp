// WHAT DRAWN EFFECTS TELL THE PLAYBACK of a Return to Castle Wolfenstein level: a brick that lands,
// a spirit that cries and one that reaches the player are only known where they are drawn, but are
// heard, and darken the view, where the snapshots are read.
//
//   rtcw_say({"sound/world/block.wav", {x, y, z}});   // heard once, with the next snapshot
//   rtcw_say(hum);                                    // each drawn frame, for as long as it hums
//   RtcwEffectsTold told = rtcw_take_effects_told();  // the rest, taken with the next snapshot
//
// What is HEARD goes into the box every game's drawing tells (client/sound/drawn_sounds.hpp). A
// sound told once is taken from it by the snapshots' reader, since its name may be a named sound's,
// which picks a file, a channel and a shake of the view; a hum is the shared playback's from there
// on.
//
// What an effect does to a body is told too (`hurts`): in the campaign the game's rules hear of it
// as this client's words, and do the harm.
//
// ge:summary Sounds, hums, harm and darkness of drawn effects, told to the playback
// ge:keywords rtcw return-to-castle-wolfenstein effect-sound hum loop bounce spirit view-dark
// ge:keywords cld spirit-harm debris-harm rtcw_say rtcw_effects_told rtcw_take_effects_told client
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

// Each numbers its own.
enum class RtcwHummer : uint8_t { kSpirit = 1, kBody, kPiece };

struct RtcwEffectHum {
  const char* name = nullptr;  // a file; text that outlives the program's run
  std::array<float, 3> at{};
  RtcwHummer of = RtcwHummer::kSpirit;
  int32_t cause = 0;  // another for each thing that hums, the same from frame to frame
  float loud = 1;     // 0 .. 1, as it is now
};

void rtcw_say(const RtcwEffectSound& sound);
void rtcw_say(const RtcwEffectHum& hum);

// The numbers the rules know them by.
enum class RtcwEffectBlow : uint8_t { kStone = 1, kSpirit };

struct RtcwEffectHurt {
  int32_t whom = 0, by = 0;  // entities
  RtcwEffectBlow what = RtcwEffectBlow::kStone;
};

struct RtcwEffectsTold {
  static constexpr size_t kMostHurts = 32;
  std::vector<RtcwEffectHurt> hurts;
  int32_t dark_ms = -1;  // when a ghost last reached the player; -1: none since last taken

  void hurt(const RtcwEffectHurt& hurt);  // past `kMostHurts` it is not told
};

RtcwEffectsTold& rtcw_effects_told();
// What was told since it was last taken.
RtcwEffectsTold rtcw_take_effects_told();

}  // namespace shooters_edge::client
