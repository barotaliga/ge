// The one list of rtcw_effect_told.hpp, filled as a frame is drawn and read with the next snapshot.
//
// ge:summary Keeps what drawn effects are heard as until the playback takes it
// ge:keywords rtcw rtcw_effect_told effect-sound hum queue
// ge:skill render audio
// ge:test tests/rtcw_effect_told_test.cpp
#include "shooters_edge/rtcw/client/rtcw_effect_told.hpp"

#include <utility>

namespace shooters_edge::client {

void RtcwEffectsTold::hear(const RtcwEffectSound& sound) {
  if (sounds.size() >= kMostSounds) sounds.erase(sounds.begin());
  sounds.push_back(sound);
}

void RtcwEffectsTold::hurt(const RtcwEffectHurt& hurt) {
  if (hurts.size() < kMostSounds) hurts.push_back(hurt);
}

RtcwEffectsTold& rtcw_effects_told() {
  static RtcwEffectsTold told;
  return told;
}

RtcwEffectsTold rtcw_take_effects_told() {
  RtcwEffectsTold& told = rtcw_effects_told();
  return {.sounds = std::exchange(told.sounds, {}),
          .hurts = std::exchange(told.hurts, {}),
          .hums = told.hums,
          .hums_ms = told.hums_ms,
          .dark_ms = std::exchange(told.dark_ms, -1)};
}

}  // namespace shooters_edge::client
