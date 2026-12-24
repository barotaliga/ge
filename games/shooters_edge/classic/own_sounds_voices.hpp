// A noise and a tone in one line each: what our own sounds' voices are written with
// (own_sounds_bank.cpp, own_sounds_items.hpp).
//
// ge:summary The two short forms our own sounds' voices are written with: a noise and a tone
// ge:keywords own-sounds noise_voice tone_voice voice-table sound-bank own_voices
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "audio/sound.hpp"

namespace ge::classic::own_voices {

using audio::Color;
using audio::FilterType;
using audio::SoundVoice;
using audio::Wave;

// A noise: how long and loud, its colour, its filter (sweeping to `to_hz`, 0: still), when it
// begins, how it rises and holds, its share of the echo.
constexpr SoundVoice noise(float ms, float volume, Color color, FilterType type, float hz,
                           float to_hz, float q, float delay_ms, float attack_ms, float hold_ms,
                           float echo) {
  return audio::noise_voice({.duration_ms = ms,
                             .volume = volume,
                             .delay_ms = delay_ms,
                             .color = color,
                             .filter = {type, hz, to_hz, q},
                             .attack_ms = attack_ms,
                             .hold_ms = hold_ms,
                             .echo = echo});
}

// A tone gliding from `hz` to `to_hz` (0: still); `low_pass` its filter (0: none).
constexpr SoundVoice tone(Wave wave, float hz, float to_hz, float ms, float volume, float drive,
                          float delay_ms, float attack_ms, float hold_ms, float echo,
                          float low_pass, float detune_cents) {
  return audio::tone_voice(
      {.wave = wave,
       .from_hz = hz,
       .to_hz = to_hz,
       .duration_ms = ms,
       .volume = volume,
       .delay_ms = delay_ms,
       .attack_ms = attack_ms,
       .hold_ms = hold_ms,
       .detune_cents = detune_cents,
       .echo = echo,
       .filter = {low_pass > 0 ? FilterType::lowpass : FilterType::none, low_pass, 0, 0},
       .drive = drive});
}

}  // namespace ge::classic::own_voices
