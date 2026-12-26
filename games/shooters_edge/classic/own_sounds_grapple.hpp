// The voices of our own grapple (own_sounds.hpp; the bank's rows name them), as the gun is made
// (content/models/view/grapple): a powder charge behind an iron grapnel, a reel of chain torn
// round, claws into stone, the pawl clicking over the ratchet as he is wound in, and the grapnel
// home in its mouth. The chain is the family: every one of them has its links in it.
//
// ge:summary The voices of our own grapple: thrown, bites, winds in, holds, comes home
// ge:keywords own-sounds grapple grapnel chain ratchet reel hook grfire grhit grpull grhang grreset
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "shooters_edge/classic/own_sounds_voices.hpp"

namespace ge::classic::own_voices {

// Two links struck together at `at`, `hz` high.
constexpr SoundVoice links(float hz, float volume, float at) {
  return noise(26, volume, Color::white, FilterType::bandpass, hz, hz * 0.8f, 5, at, 0, 0, 0.1f);
}
// The pawl falling into the ratchet's next tooth.
constexpr SoundVoice tooth(float volume, float at) {
  return noise(16, volume, Color::white, FilterType::bandpass, 1900, 1300, 2.2f, at, 0, 0, 0.05f);
}

inline constexpr SoundVoice kGrappleThrown[] = {
    noise(9, 0.6f, Color::white, FilterType::highpass, 1200, 0, 0, 0, 0, 0, 0.1f),
    tone(Wave::sine, 150, 46, 170, 0.7f, 0.6f, 0, 0, 0, 0, 0, 0),
    noise(150, 0.45f, Color::pink, FilterType::lowpass, 1900, 320, 0, 0, 0, 0, 0.1f),
    tone(Wave::sine, 913, 0, 200, 0.10f, 0, 6, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 2147, 0, 120, 0.06f, 0, 6, 0, 0, 0.2f, 0, 0),
    // The chain running out over the roller, slower as it goes.
    noise(430, 0.28f, Color::white, FilterType::bandpass, 3100, 2100, 2.4f, 40, 30, 120, 0.1f),
    links(3400, 0.34f, 60),
    links(2900, 0.34f, 100),
    links(3600, 0.32f, 145),
    links(3000, 0.30f, 196),
    links(3300, 0.26f, 254),
    links(2800, 0.22f, 320),
    links(3100, 0.17f, 396),
};
// Four claws and a point into a wall: a thud, grit, the iron ringing short.
inline constexpr SoundVoice kGrappleBites[] = {
    noise(7, 0.6f, Color::white, FilterType::highpass, 1800, 0, 0, 0, 0, 0, 0.1f),
    tone(Wave::sine, 190, 70, 120, 0.6f, 0.4f, 0, 0, 0, 0.1f, 0, 0),
    noise(110, 0.45f, Color::brown, FilterType::bandpass, 900, 380, 1, 0, 0, 0, 0.1f),
    tone(Wave::sine, 1243, 0, 240, 0.15f, 0, 2, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 2981, 0, 130, 0.08f, 0, 2, 0, 0, 0.2f, 0, 0),
    noise(160, 0.18f, Color::pink, FilterType::highpass, 2600, 3600, 0, 50, 10, 20, 0.1f),
    links(2700, 0.2f, 90),
};
// The ratchet: teeth going by faster and faster, the chain grinding under them.
inline constexpr SoundVoice kGrappleDraws[] = {
    noise(820, 0.24f, Color::pink, FilterType::bandpass, 700, 1150, 1.4f, 0, 60, 480, 0),
    tone(Wave::saw, 62, 96, 820, 0.14f, 0.4f, 0, 60, 480, 0, 520, 0),
    tooth(0.5f, 0),
    tooth(0.5f, 96),
    tooth(0.5f, 180),
    tooth(0.5f, 256),
    tooth(0.5f, 326),
    tooth(0.5f, 390),
    tooth(0.5f, 450),
    tooth(0.5f, 508),
    tooth(0.5f, 564),
    tooth(0.46f, 620),
    tooth(0.4f, 676),
    tooth(0.32f, 732),
};
// Wound in: the pawl holds, the chain creaks tight.
inline constexpr SoundVoice kGrappleHangs[] = {
    tooth(0.6f, 0),
    tone(Wave::sine, 240, 170, 90, 0.4f, 0.2f, 0, 0, 0, 0, 0, 0),
    links(2400, 0.3f, 24),
    noise(260, 0.26f, Color::pink, FilterType::bandpass, 520, 860, 6, 60, 60, 60, 0),
    links(2900, 0.16f, 210),
};
// The grapnel slams into the mouth, the last of the chain behind it.
inline constexpr SoundVoice kGrappleHome[] = {
    links(3200, 0.24f, 0),
    links(2800, 0.28f, 34),
    noise(8, 0.55f, Color::white, FilterType::highpass, 1500, 0, 0, 70, 0, 0, 0.1f),
    tone(Wave::sine, 260, 118, 110, 0.55f, 0.3f, 70, 0, 0, 0, 0, 0),
    noise(70, 0.4f, Color::pink, FilterType::bandpass, 1100, 520, 1.2f, 70, 0, 0, 0),
    tone(Wave::sine, 731, 0, 210, 0.14f, 0, 72, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1867, 0, 130, 0.07f, 0, 72, 0, 0, 0.2f, 0, 0),
    tooth(0.3f, 150),
};

}  // namespace ge::classic::own_voices
