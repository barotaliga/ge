// What rtcw_effect_told.hpp says: the shared box filled with this game's numbers, and the harm and
// the darkness kept as a frame is drawn, read with the next snapshot.
//
// ge:summary Tells the shared box what drawn effects sound like; keeps their harm until taken
// ge:keywords rtcw rtcw_effect_told effect-sound hum rtcw_say
// ge:skill render audio
// ge:test tests/rtcw_effect_told_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"

#include <string_view>
#include <utility>

#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_loops_heard.hpp"

namespace shooters_edge::client {

void rtcw_say(const RtcwEffectSound& sound) {
  DemoSound s;
  s.entity = sound.entity;
  s.name = sound.name;
  s.origin = {sound.at[0], sound.at[1], sound.at[2]};
  drawn_sounds().once(s);
}

void rtcw_say(const RtcwEffectHum& hum) {
  // The playback finds a hum's file under the sounds' folder; what is left is the same static text.
  constexpr std::string_view kFolder = "sound/";
  const char* file = hum.name;
  if (std::string_view(file).starts_with(kFolder)) file += kFolder.size();
  constexpr float kPerUnit = 1000;  // the box's attenuation 1 dies out at this many units
  constexpr float kAsLoops = kPerUnit / (kRtcwLoopReach * (1 + kRtcwLoopFull));
  drawn_sounds().hum({.id = hum_id(static_cast<uint32_t>(hum.of), hum.cause),
                      .name = file,
                      .at = {hum.at[0], hum.at[1], hum.at[2]},
                      .volume = hum.loud * kRtcwLoopLoudest,
                      .attenuation = kAsLoops});
}

void RtcwEffectsTold::hurt(const RtcwEffectHurt& hurt) {
  if (hurts.size() < kMostHurts) hurts.push_back(hurt);
}

RtcwEffectsTold& rtcw_effects_told() {
  static RtcwEffectsTold told;
  return told;
}

RtcwEffectsTold rtcw_take_effects_told() { return std::exchange(rtcw_effects_told(), {}); }

}  // namespace shooters_edge::client
