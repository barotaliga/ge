// The voices of our own arms that only Return to Castle Wolfenstein has a place for
// (own_sounds.hpp; the bank's rows name them): eight more shots, a stream of fire, and hands at
// work on a magazine, a bolt or a tank. A shot is made as the first sets' are, a crack, a body, the
// metal after it; what tells these apart is how long the crack hangs and how much iron moves:
//
// - the heavy pistol is all body; the submachine gun is quick and wooden; the silent gun is its own
//   bolt and a breath; the automatic rifle cracks and rings; the scoped rifle rolls away over the
//   hills, its bolt worked after; the night rifle is that rifle muffled.
//
// ge:summary The voices of our own rifles, pistols, flamethrower and reloads for later games
// ge:keywords own-sounds heavy-pistol submachine-gun silencer rifle bolt flamethrower reload voices
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "shooters_edge/classic/own_sounds_voices.hpp"

namespace ge::classic::own_voices {

inline constexpr SoundVoice kHeavyPistolFire[] = {
    noise(95, 0.52f, Color::white, FilterType::lowpass, 7600, 600, 0, 0, 0, 0, 0),
    tone(Wave::sine, 165, 46, 170, 0.62f, 0.7f, 0, 0, 0, 0, 0, 0),
    noise(330, 0.17f, Color::pink, FilterType::lowpass, 1300, 220, 0, 0, 0, 0, 0.25f),
    tone(Wave::sine, 1380, 0, 60, 0.07f, 0, 58, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3790, 0, 40, 0.04f, 0, 58, 0, 0, 0, 0, 0),
    noise(5, 0.1f, Color::white, FilterType::highpass, 2400, 0, 0, 58, 0, 0, 0),
    tone(Wave::sine, 1120, 0, 60, 0.06f, 0, 104, 0, 0, 0, 0, 0),
    noise(5, 0.08f, Color::white, FilterType::highpass, 2400, 0, 0, 104, 0, 0, 0),
};
inline constexpr SoundVoice kSubmachineGunFire[] = {
    noise(62, 0.48f, Color::white, FilterType::lowpass, 6800, 700, 0, 0, 0, 0, 0),
    tone(Wave::sine, 205, 66, 90, 0.52f, 0.55f, 0, 0, 0, 0, 0, 0),
    tone(Wave::triangle, 390, 250, 60, 0.12f, 0, 2, 0, 0, 0, 1500, 0),
    noise(190, 0.13f, Color::pink, FilterType::lowpass, 1200, 260, 0, 0, 0, 0, 0.15f),
    tone(Wave::sine, 1540, 0, 40, 0.05f, 0, 40, 0, 0, 0, 0, 0),
    noise(5, 0.08f, Color::white, FilterType::highpass, 2200, 0, 0, 40, 0, 0, 0),
};
// The bolt is louder than the shot.
inline constexpr SoundVoice kSilentGunFire[] = {
    noise(70, 0.3f, Color::pink, FilterType::bandpass, 1150, 480, 0.8f, 0, 2, 0, 0),
    tone(Wave::sine, 150, 74, 70, 0.26f, 0.2f, 0, 2, 0, 0, 0, 0),
    noise(6, 0.26f, Color::white, FilterType::highpass, 2600, 0, 0, 16, 0, 0, 0),
    tone(Wave::sine, 1260, 0, 45, 0.12f, 0, 16, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3460, 0, 28, 0.06f, 0, 16, 0, 0, 0, 0, 0),
    noise(6, 0.2f, Color::white, FilterType::highpass, 2600, 0, 0, 62, 0, 0, 0),
    tone(Wave::sine, 1010, 0, 45, 0.1f, 0, 62, 0, 0, 0, 0, 0),
};
inline constexpr SoundVoice kAutomaticRifleFire[] = {
    noise(85, 0.58f, Color::white, FilterType::lowpass, 9800, 900, 0, 0, 0, 0, 0),
    tone(Wave::sine, 190, 52, 125, 0.56f, 0.65f, 0, 0, 0, 0, 0, 0),
    noise(360, 0.17f, Color::pink, FilterType::lowpass, 1900, 260, 0, 0, 0, 0, 0.3f),
    tone(Wave::sine, 2050, 0, 90, 0.06f, 0, 30, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 5620, 0, 50, 0.03f, 0, 30, 0, 0, 0.1f, 0, 0),
    noise(5, 0.08f, Color::white, FilterType::highpass, 2600, 0, 0, 30, 0, 0, 0),
};
// One shot, and the hills give it back.
inline constexpr SoundVoice kScopedRifleFire[] = {
    noise(150, 0.66f, Color::white, FilterType::lowpass, 9200, 480, 0, 0, 0, 0, 0.2f),
    tone(Wave::sine, 150, 36, 230, 0.62f, 0.75f, 0, 0, 0, 0.1f, 0, 0),
    noise(1100, 0.22f, Color::pink, FilterType::lowpass, 1500, 160, 0, 10, 0, 0, 0.45f),
    noise(420, 0.09f, Color::pink, FilterType::bandpass, 700, 420, 1, 360, 90, 0, 0.5f),
};
inline constexpr SoundVoice kNightRifleFire[] = {
    noise(110, 0.42f, Color::pink, FilterType::lowpass, 2600, 380, 0, 0, 2, 0, 0),
    tone(Wave::sine, 132, 44, 150, 0.46f, 0.5f, 0, 2, 0, 0, 0, 0),
    noise(240, 0.12f, Color::white, FilterType::bandpass, 2300, 900, 1.6f, 8, 20, 0, 0.1f),
    tone(Wave::sine, 1160, 0, 70, 0.08f, 0, 48, 0, 0, 0, 0, 0),
    noise(6, 0.12f, Color::white, FilterType::highpass, 2400, 0, 0, 48, 0, 0, 0),
};
// Any of them heard from far off: the crack is gone, the roll is left.
inline constexpr SoundVoice kFarShot[] = {
    noise(620, 0.4f, Color::brown, FilterType::lowpass, 900, 150, 0, 0, 14, 0, 0.4f),
    tone(Wave::sine, 92, 38, 260, 0.4f, 0.3f, 0, 10, 0, 0.2f, 0, 0),
};

// The flamethrower: the pilot's pop, and the stream.
inline constexpr SoundVoice kFlameStart[] = {
    noise(8, 0.3f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    noise(260, 0.62f, Color::brown, FilterType::lowpass, 500, 1900, 0, 20, 110, 30, 0.1f),
    tone(Wave::sine, 84, 52, 220, 0.44f, 0.4f, 24, 12, 0, 0, 0, 0),
};
inline constexpr SoundVoice kFlameRun[] = {
    noise(1600, 0.62f, Color::brown, FilterType::lowpass, 1250, 0, 0, 0, 5, 1590, 0),
    noise(1600, 0.26f, Color::pink, FilterType::bandpass, 2300, 0, 0.7f, 0, 5, 1590, 0),
    noise(520, 0.24f, Color::pink, FilterType::bandpass, 620, 1300, 1, 240, 220, 0, 0),
    noise(480, 0.2f, Color::pink, FilterType::bandpass, 1200, 560, 1, 900, 200, 0, 0),
};
// The pilot alone, licking at the nozzle.
inline constexpr SoundVoice kFlameIdle[] = {
    noise(1200, 0.3f, Color::brown, FilterType::lowpass, 620, 0, 0, 0, 5, 1190, 0),
    noise(1200, 0.09f, Color::white, FilterType::bandpass, 3300, 0, 1.2f, 0, 5, 1190, 0),
};

// Hands at work. A magazine: the catch, the empty one drawn, the full one home, the slide let go.
inline constexpr SoundVoice kReloadMagazine[] = {
    noise(7, 0.3f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1240, 0, 50, 0.14f, 0, 0, 0, 0, 0, 0, 0),
    noise(130, 0.2f, Color::white, FilterType::bandpass, 1700, 1000, 1.2f, 90, 20, 30, 0),
    noise(150, 0.16f, Color::pink, FilterType::bandpass, 600, 900, 1.2f, 560, 60, 20, 0),
    noise(110, 0.24f, Color::white, FilterType::bandpass, 1000, 1800, 1.2f, 860, 20, 20, 0),
    tone(Wave::sine, 420, 230, 80, 0.36f, 0.2f, 985, 0, 0, 0, 0, 0),
    noise(9, 0.4f, Color::white, FilterType::highpass, 1800, 0, 0, 985, 0, 0, 0),
    noise(60, 0.2f, Color::white, FilterType::bandpass, 1900, 1200, 1.2f, 1330, 0, 0, 0),
    tone(Wave::sine, 880, 0, 80, 0.24f, 0, 1430, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2420, 0, 50, 0.11f, 0, 1430, 0, 0, 0, 0, 0),
    noise(8, 0.38f, Color::white, FilterType::highpass, 2000, 0, 0, 1430, 0, 0, 0),
};
// Rounds pressed down out of a clip, one after another, and the bolt shut on them.
inline constexpr SoundVoice kReloadClip[] = {
    noise(80, 0.24f, Color::white, FilterType::bandpass, 1900, 1100, 1.2f, 0, 10, 10, 0),
    tone(Wave::sine, 980, 0, 60, 0.18f, 0, 90, 0, 0, 0, 0, 0),
    noise(30, 0.26f, Color::white, FilterType::bandpass, 2300, 1500, 1.4f, 520, 0, 0, 0),
    noise(30, 0.26f, Color::white, FilterType::bandpass, 2400, 1600, 1.4f, 610, 0, 0, 0),
    noise(30, 0.27f, Color::white, FilterType::bandpass, 2500, 1700, 1.4f, 700, 0, 0, 0),
    noise(30, 0.27f, Color::white, FilterType::bandpass, 2600, 1800, 1.4f, 790, 0, 0, 0),
    tone(Wave::sine, 1900, 0, 140, 0.12f, 0, 1010, 0, 0, 0.1f, 0, 0),
    noise(80, 0.24f, Color::white, FilterType::bandpass, 1200, 2100, 1.2f, 1240, 10, 10, 0),
    tone(Wave::sine, 760, 0, 80, 0.26f, 0, 1330, 0, 0, 0, 0, 0),
    noise(9, 0.38f, Color::white, FilterType::highpass, 1900, 0, 0, 1330, 0, 0, 0),
};
// A tube screwed on, or off: a thread, and it seats.
inline constexpr SoundVoice kTubeTurned[] = {
    noise(110, 0.24f, Color::white, FilterType::bandpass, 2600, 2100, 2, 0, 30, 30, 0),
    noise(110, 0.24f, Color::white, FilterType::bandpass, 2500, 2000, 2, 210, 30, 30, 0),
    noise(110, 0.25f, Color::white, FilterType::bandpass, 2400, 1900, 2, 410, 30, 30, 0),
    tone(Wave::sine, 700, 0, 90, 0.24f, 0, 600, 0, 0, 0, 0, 0),
    noise(8, 0.34f, Color::white, FilterType::highpass, 2100, 0, 0, 600, 0, 0, 0),
};
// Too hot to fire: it hisses, and the iron ticks as it gives.
inline constexpr SoundVoice kOverheat[] = {
    noise(900, 0.4f, Color::white, FilterType::bandpass, 5200, 3000, 1, 0, 30, 220, 0.1f),
    tone(Wave::sine, 1870, 0, 60, 0.1f, 0, 420, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 1610, 0, 60, 0.1f, 0, 640, 0, 0, 0.1f, 0, 0),
};

}  // namespace ge::classic::own_voices
