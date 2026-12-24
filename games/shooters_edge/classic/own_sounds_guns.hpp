// The voices of our own weapons for the first three games (own_sounds.hpp; the bank's rows name
// them): shots, spins, blasts, bounces, and a gun or its ammunition taken up.
//
// ge:summary The voices of our own weapons for Quake to Quake III: shots, blasts, bounces, loops
// ge:keywords own-sounds weapon-sound voices shot blast loop saw rail plasma room-clearer nailgun
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "shooters_edge/classic/own_sounds_voices.hpp"

namespace ge::classic::own_voices {

inline constexpr SoundVoice kPistolFire[] = {
    noise(80, 0.5f, Color::white, FilterType::lowpass, 10000, 900, 0, 0, 0, 0, 0),
    tone(Wave::sine, 230, 70, 90, 0.42f, 0.5f, 0, 0, 0, 0, 0, 0),
    noise(260, 0.12f, Color::pink, FilterType::lowpass, 1700, 350, 0, 0, 0, 0, 0.2f),
    tone(Wave::sine, 2300, 0, 50, 0.07f, 0, 42, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6348, 0, 35, 0.042f, 0, 42, 0, 0, 0, 0, 0),
    tone(Wave::sine, 12420, 0, 22, 0.0245f, 0, 42, 0, 0, 0, 0, 0),
    noise(5, 0.098f, Color::white, FilterType::highpass, 2500, 0, 0, 42, 0, 0, 0),
    tone(Wave::sine, 1700, 0, 45, 0.05f, 0, 78, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4692, 0, 31, 0.03f, 0, 78, 0, 0, 0, 0, 0),
    tone(Wave::sine, 9180, 0, 20, 0.0175f, 0, 78, 0, 0, 0, 0, 0),
    noise(5, 0.07f, Color::white, FilterType::highpass, 2500, 0, 0, 78, 0, 0, 0),
};

inline constexpr SoundVoice kMachineGunFire[] = {
    noise(70, 0.5f, Color::white, FilterType::lowpass, 9000, 800, 0, 0, 0, 0, 0),
    tone(Wave::sine, 180, 55, 95, 0.5f, 0.6f, 0, 0, 0, 0, 0, 0),
    noise(220, 0.12f, Color::pink, FilterType::lowpass, 1500, 300, 0, 0, 0, 0, 0.15f),
    tone(Wave::sine, 1900, 0, 45, 0.05f, 0, 34, 0, 0, 0, 0, 0),
    tone(Wave::sine, 5244, 0, 31, 0.03f, 0, 34, 0, 0, 0, 0, 0),
    tone(Wave::sine, 10260, 0, 20, 0.0175f, 0, 34, 0, 0, 0, 0, 0),
    noise(5, 0.07f, Color::white, FilterType::highpass, 2500, 0, 0, 34, 0, 0, 0),
};

inline constexpr SoundVoice kMinigunWindUp[] = {
    tone(Wave::saw, 38, 150, 620, 0.22f, 0.3f, 0, 260, 300, 0, 1400, 0),
    tone(Wave::triangle, 76, 300, 620, 0.1f, 0, 0, 260, 300, 0, 0, 0),
    noise(620, 0.1f, Color::pink, FilterType::bandpass, 500, 2200, 1.2f, 0, 260, 300, 0),
    tone(Wave::sine, 900, 0, 70, 0.1f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2484, 0, 49, 0.06f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4860, 0, 32, 0.035f, 0, 0, 0, 0, 0, 0, 0),
    noise(5, 0.14f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kMinigunSpin[] = {
    tone(Wave::saw, 150, 0, 900, 0.2f, 0.3f, 0, 5, 890, 0, 1400, 9),
    tone(Wave::triangle, 300, 0, 900, 0.08f, 0, 0, 5, 890, 0, 0, 7),
    noise(900, 0.12f, Color::pink, FilterType::bandpass, 2200, 0, 1.2f, 0, 5, 890, 0),
};

inline constexpr SoundVoice kMinigunWindDown[] = {
    tone(Wave::saw, 150, 30, 900, 0.2f, 0.3f, 0, 5, 300, 0, 1200, 0),
    tone(Wave::triangle, 300, 60, 900, 0.08f, 0, 0, 5, 300, 0, 0, 0),
    noise(900, 0.1f, Color::pink, FilterType::bandpass, 2000, 350, 1.2f, 0, 5, 300, 0),
    tone(Wave::sine, 700, 0, 80, 0.05f, 0, 820, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1932, 0, 56, 0.03f, 0, 820, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3780, 0, 36, 0.0175f, 0, 820, 0, 0, 0, 0, 0),
    noise(5, 0.07f, Color::white, FilterType::highpass, 2500, 0, 0, 820, 0, 0, 0),
};

inline constexpr SoundVoice kShotgunFire[] = {
    noise(170, 0.6f, Color::white, FilterType::lowpass, 6500, 350, 0, 0, 0, 0, 0),
    tone(Wave::sine, 135, 40, 240, 0.6f, 0.75f, 0, 0, 0, 0, 0, 0),
    noise(480, 0.2f, Color::pink, FilterType::lowpass, 1200, 180, 0, 0, 0, 0, 0.25f),
    tone(Wave::sine, 1250, 0, 60, 0.07f, 0, 330, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3450, 0, 42, 0.042f, 0, 330, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6750, 0, 27, 0.0245f, 0, 330, 0, 0, 0, 0, 0),
    noise(5, 0.098f, Color::white, FilterType::highpass, 2500, 0, 0, 330, 0, 0, 0),
    noise(70, 0.06f, Color::white, FilterType::bandpass, 1800, 900, 1, 335, 0, 0, 0),
    tone(Wave::sine, 1650, 0, 55, 0.09f, 0, 470, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4554, 0, 38, 0.054f, 0, 470, 0, 0, 0, 0, 0),
    tone(Wave::sine, 8910, 0, 25, 0.0315f, 0, 470, 0, 0, 0, 0, 0),
    noise(5, 0.126f, Color::white, FilterType::highpass, 2500, 0, 0, 470, 0, 0, 0),
    noise(55, 0.06f, Color::white, FilterType::bandpass, 1400, 2400, 1, 440, 0, 0, 0),
};

inline constexpr SoundVoice kDoubleShotgunFire[] = {
    noise(210, 0.7f, Color::white, FilterType::lowpass, 5200, 260, 0, 0, 0, 0, 0),
    noise(150, 0.4f, Color::white, FilterType::lowpass, 7000, 500, 0, 9, 0, 0, 0),
    tone(Wave::sine, 108, 30, 330, 0.7f, 0.85f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 74, 26, 360, 0.4f, 0.5f, 9, 0, 0, 0, 0, 0),
    noise(700, 0.26f, Color::pink, FilterType::lowpass, 1000, 130, 0, 0, 0, 0, 0.35f),
};

inline constexpr SoundVoice kNailgunFire[] = {
    noise(55, 0.35f, Color::white, FilterType::bandpass, 3400, 1300, 0.9f, 0, 0, 0, 0),
    tone(Wave::triangle, 1250, 520, 42, 0.18f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 210, 90, 50, 0.25f, 0.3f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2700, 0, 40, 0.05f, 0, 9, 0, 0, 0, 0, 0),
    tone(Wave::sine, 7452, 0, 28, 0.03f, 0, 9, 0, 0, 0, 0, 0),
    tone(Wave::sine, 14580, 0, 18, 0.0175f, 0, 9, 0, 0, 0, 0, 0),
    noise(5, 0.07f, Color::white, FilterType::highpass, 2500, 0, 0, 9, 0, 0, 0),
};

inline constexpr SoundVoice kHeavyNailgunFire[] = {
    noise(75, 0.42f, Color::white, FilterType::bandpass, 2300, 700, 0.9f, 0, 0, 0, 0),
    tone(Wave::triangle, 760, 300, 55, 0.2f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 160, 58, 80, 0.42f, 0.45f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1750, 0, 50, 0.06f, 0, 12, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4830, 0, 35, 0.036f, 0, 12, 0, 0, 0, 0, 0),
    tone(Wave::sine, 9450, 0, 22, 0.021f, 0, 12, 0, 0, 0, 0, 0),
    noise(5, 0.084f, Color::white, FilterType::highpass, 2500, 0, 0, 12, 0, 0, 0),
};

inline constexpr SoundVoice kNailHit[] = {
    tone(Wave::sine, 3300, 0, 90, 0.2f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 9108, 0, 63, 0.12f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 17820, 0, 40, 0.07f, 0, 0, 0, 0, 0, 0, 0),
    noise(5, 0.28f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    noise(18, 0.3f, Color::white, FilterType::highpass, 3000, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 420, 200, 22, 0.2f, 0, 0, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kRicochet1[] = {
    tone(Wave::triangle, 3100, 1500, 340, 0.2f, 0, 0, 2, 40, 0.2f, 0, 0),
    tone(Wave::sine, 4681, 2100, 240, 0.08f, 0, 0, 2, 0, 0, 0, 0),
    noise(14, 0.35f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    noise(200, 0.05f, Color::white, FilterType::bandpass, 3100, 1500, 4, 0, 0, 0, 0),
};

inline constexpr SoundVoice kRicochet2[] = {
    tone(Wave::triangle, 2500, 1900, 340, 0.2f, 0, 0, 2, 40, 0.2f, 0, 0),
    tone(Wave::sine, 3775, 2660, 240, 0.08f, 0, 0, 2, 0, 0, 0, 0),
    noise(14, 0.35f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    noise(200, 0.05f, Color::white, FilterType::bandpass, 2500, 1900, 4, 0, 0, 0, 0),
};

inline constexpr SoundVoice kRicochet3[] = {
    tone(Wave::triangle, 3900, 1300, 340, 0.2f, 0, 0, 2, 40, 0.2f, 0, 0),
    tone(Wave::sine, 5889, 1820, 240, 0.08f, 0, 0, 2, 0, 0, 0, 0),
    noise(14, 0.35f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    noise(200, 0.05f, Color::white, FilterType::bandpass, 3900, 1300, 4, 0, 0, 0, 0),
};

inline constexpr SoundVoice kGrenadeLaunch[] = {
    tone(Wave::sine, 250, 82, 190, 0.6f, 0.35f, 0, 0, 0, 0, 0, 0),
    noise(160, 0.4f, Color::white, FilterType::bandpass, 760, 260, 2.5f, 0, 0, 0, 0),
    noise(35, 0.2f, Color::white, FilterType::lowpass, 3500, 900, 0, 0, 0, 0, 0),
    noise(300, 0.08f, Color::pink, FilterType::lowpass, 900, 250, 0, 0, 0, 0, 0.2f),
    tone(Wave::sine, 640, 0, 90, 0.07f, 0, 150, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1766, 0, 63, 0.042f, 0, 150, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3456, 0, 40, 0.0245f, 0, 150, 0, 0, 0, 0, 0),
    noise(5, 0.098f, Color::white, FilterType::highpass, 2500, 0, 0, 150, 0, 0, 0),
};

inline constexpr SoundVoice kBombBounce1[] = {
    tone(Wave::sine, 390, 370, 70, 0.3f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1070, 0, 60, 0.14f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1910, 0, 40, 0.08f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 120, 70, 70, 0.45f, 0.2f, 0, 0, 0, 0, 0, 0),
    noise(14, 0.25f, Color::white, FilterType::lowpass, 2600, 0, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kRocketLaunch[] = {
    noise(60, 0.4f, Color::white, FilterType::lowpass, 7000, 1500, 0, 0, 0, 0, 0),
    tone(Wave::sine, 105, 36, 280, 0.5f, 0.6f, 0, 0, 0, 0, 0, 0),
    noise(620, 0.45f, Color::pink, FilterType::bandpass, 650, 2300, 0.8f, 0, 14, 150, 0.15f),
    noise(620, 0.25f, Color::brown, FilterType::lowpass, 700, 250, 0, 0, 10, 200, 0),
    tone(Wave::sine, 980, 0, 80, 0.06f, 0, 20, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2705, 0, 56, 0.036f, 0, 20, 0, 0, 0, 0, 0),
    tone(Wave::sine, 5292, 0, 36, 0.021f, 0, 20, 0, 0, 0, 0, 0),
    noise(5, 0.084f, Color::white, FilterType::highpass, 2500, 0, 0, 20, 0, 0, 0),
};

inline constexpr SoundVoice kRocketFly[] = {
    noise(1300, 0.4f, Color::pink, FilterType::bandpass, 850, 0, 0.7f, 0, 5, 1290, 0),
    noise(1300, 0.5f, Color::brown, FilterType::lowpass, 420, 0, 0, 0, 5, 1290, 0),
    tone(Wave::saw, 58, 0, 1300, 0.12f, 0.4f, 0, 5, 1290, 0, 500, 14),
};

inline constexpr SoundVoice kBlast[] = {
    noise(70, 0.7f, Color::white, FilterType::lowpass, 11000, 1500, 0, 0, 0, 0, 0),
    noise(1000, 0.7f, Color::pink, FilterType::lowpass, 3800, 110, 0, 0, 0, 0, 0.3f),
    tone(Wave::sine, 82, 23, 620, 0.9f, 0.85f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 47, 20, 800, 0.4f, 0.3f, 20, 0, 0, 0, 0, 0),
    noise(40, 0.07f, Color::white, FilterType::bandpass, 2600, 1700, 2, 330, 0, 0, 0),
    noise(35, 0.06f, Color::white, FilterType::bandpass, 3300, 2100, 2, 455, 0, 0, 0),
    noise(45, 0.05f, Color::white, FilterType::bandpass, 1900, 1300, 2, 560, 0, 0, 0),
    noise(30, 0.045f, Color::white, FilterType::bandpass, 2900, 1900, 2, 690, 0, 0, 0),
};

inline constexpr SoundVoice kLightningStart[] = {
    tone(Wave::saw, 60, 240, 130, 0.35f, 0.9f, 0, 8, 50, 0, 4500, 0),
    noise(45, 0.6f, Color::white, FilterType::highpass, 2000, 0, 0, 60, 0, 0, 0),
    noise(300, 0.3f, Color::white, FilterType::bandpass, 6000, 3000, 0.8f, 60, 0, 0, 0),
    tone(Wave::saw, 120, 110, 380, 0.3f, 0.9f, 60, 0, 200, 0, 3200, 22),
    noise(14, 0.3f, Color::white, FilterType::highpass, 2600, 0, 0, 37, 0, 0, 0),
    noise(17, 0.3f, Color::white, FilterType::highpass, 3100, 0, 0, 115, 0, 0, 0),
    noise(20, 0.3f, Color::white, FilterType::highpass, 3600, 0, 0, 184, 0, 0, 0),
    noise(14, 0.3f, Color::white, FilterType::highpass, 4100, 0, 0, 267, 0, 0, 0),
};

inline constexpr SoundVoice kLightningRun[] = {
    tone(Wave::saw, 118, 0, 900, 0.25f, 0.9f, 0, 3, 890, 0, 3200, 22),
    tone(Wave::square, 59, 0, 900, 0.2f, 0.5f, 0, 3, 890, 0, 700, 0),
    noise(900, 0.2f, Color::white, FilterType::bandpass, 5200, 0, 0.8f, 0, 3, 890, 0),
    noise(900, 0.12f, Color::white, FilterType::bandpass, 2300, 0, 3, 0, 3, 890, 0),
    noise(14, 0.3f, Color::white, FilterType::highpass, 2600, 0, 0, 37, 0, 0, 0),
    noise(17, 0.3f, Color::white, FilterType::highpass, 3100, 0, 0, 115, 0, 0, 0),
    noise(20, 0.3f, Color::white, FilterType::highpass, 3600, 0, 0, 184, 0, 0, 0),
    noise(14, 0.3f, Color::white, FilterType::highpass, 4100, 0, 0, 267, 0, 0, 0),
    noise(17, 0.3f, Color::white, FilterType::highpass, 2600, 0, 0, 342, 0, 0, 0),
    noise(20, 0.3f, Color::white, FilterType::highpass, 3100, 0, 0, 407, 0, 0, 0),
    noise(14, 0.3f, Color::white, FilterType::highpass, 3600, 0, 0, 486, 0, 0, 0),
    noise(17, 0.3f, Color::white, FilterType::highpass, 4100, 0, 0, 557, 0, 0, 0),
    noise(20, 0.3f, Color::white, FilterType::highpass, 2600, 0, 0, 618, 0, 0, 0),
    noise(14, 0.3f, Color::white, FilterType::highpass, 3100, 0, 0, 693, 0, 0, 0),
    noise(17, 0.3f, Color::white, FilterType::highpass, 3600, 0, 0, 760, 0, 0, 0),
};

inline constexpr SoundVoice kLightningIdle[] = {
    tone(Wave::sine, 60, 0, 1300, 0.25f, 0, 0, 5, 1290, 0, 0, 0),
    tone(Wave::triangle, 120, 0, 1300, 0.14f, 0, 0, 5, 1290, 0, 0, 6),
    noise(1300, 0.02f, Color::white, FilterType::bandpass, 4000, 0, 2, 0, 5, 1290, 0),
    noise(8, 0.06f, Color::white, FilterType::highpass, 3500, 0, 0, 410, 0, 0, 0),
    noise(8, 0.05f, Color::white, FilterType::highpass, 3500, 0, 0, 930, 0, 0, 0),
};

inline constexpr SoundVoice kLightningHit1[] = {
    noise(150, 0.2f, Color::white, FilterType::bandpass, 4600, 2600, 1.2f, 0, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 1800, 0, 0, 8, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 2200, 0, 0, 37, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 2600, 0, 0, 66, 0, 0, 0),
    tone(Wave::saw, 240, 120, 110, 0.2f, 0.8f, 0, 0, 0, 0, 3500, 0),
};

inline constexpr SoundVoice kLightningHit2[] = {
    noise(150, 0.2f, Color::white, FilterType::bandpass, 4600, 2600, 1.2f, 0, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 1800, 0, 0, 8, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 2200, 0, 0, 46, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 2600, 0, 0, 84, 0, 0, 0),
    tone(Wave::saw, 240, 120, 110, 0.2f, 0.8f, 0, 0, 0, 0, 3500, 0),
};

inline constexpr SoundVoice kLightningHit3[] = {
    noise(150, 0.2f, Color::white, FilterType::bandpass, 4600, 2600, 1.2f, 0, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 1800, 0, 0, 8, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 2200, 0, 0, 55, 0, 0, 0),
    noise(16, 0.5f, Color::white, FilterType::highpass, 2600, 0, 0, 102, 0, 0, 0),
    tone(Wave::saw, 240, 120, 110, 0.2f, 0.8f, 0, 0, 0, 0, 3500, 0),
};

inline constexpr SoundVoice kPlasmaFire[] = {
    tone(Wave::triangle, 1150, 240, 125, 0.34f, 0, 0, 1, 0, 0, 0, 10),
    tone(Wave::sine, 2300, 520, 80, 0.1f, 0, 0, 0, 0, 0, 0, 0),
    noise(70, 0.26f, Color::white, FilterType::bandpass, 2600, 800, 1.5f, 0, 0, 0, 0),
    tone(Wave::sine, 190, 85, 80, 0.34f, 0.3f, 0, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kPlasmaHit[] = {
    noise(170, 0.42f, Color::white, FilterType::lowpass, 4200, 450, 0, 0, 0, 0, 0),
    tone(Wave::triangle, 560, 110, 130, 0.3f, 0, 0, 0, 0, 0, 0, 0),
    noise(230, 0.08f, Color::white, FilterType::bandpass, 5200, 2600, 3, 0, 0, 0, 0),
};

inline constexpr SoundVoice kPlasmaFly[] = {
    tone(Wave::triangle, 232, 0, 1000, 0.2f, 0, 0, 5, 990, 0, 0, 18),
    tone(Wave::sine, 349, 0, 1000, 0.08f, 0, 0, 5, 990, 0, 0, 12),
    noise(1000, 0.09f, Color::white, FilterType::bandpass, 1500, 0, 2, 0, 5, 990, 0),
};

inline constexpr SoundVoice kPlasmaIdle[] = {
    tone(Wave::triangle, 98, 0, 1100, 0.2f, 0, 0, 5, 1090, 0, 0, 10),
    tone(Wave::sine, 196, 0, 1100, 0.09f, 0, 0, 5, 1090, 0, 0, 8),
    noise(1100, 0.05f, Color::white, FilterType::bandpass, 900, 0, 2, 0, 5, 1090, 0),
};

inline constexpr SoundVoice kPlasmaWindDown[] = {
    tone(Wave::triangle, 196, 60, 480, 0.2f, 0, 0, 5, 80, 0, 0, 10),
    noise(420, 0.12f, Color::white, FilterType::bandpass, 1400, 350, 1.5f, 0, 5, 0, 0),
    noise(90, 0.12f, Color::white, FilterType::highpass, 3500, 0, 0, 330, 0, 0, 0),
    tone(Wave::sine, 1400, 0, 50, 0.05f, 0, 430, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3864, 0, 35, 0.03f, 0, 430, 0, 0, 0, 0, 0),
    tone(Wave::sine, 7560, 0, 22, 0.0175f, 0, 430, 0, 0, 0, 0, 0),
    noise(5, 0.07f, Color::white, FilterType::highpass, 2500, 0, 0, 430, 0, 0, 0),
};

inline constexpr SoundVoice kRailFire[] = {
    noise(55, 0.7f, Color::white, FilterType::lowpass, 12000, 2500, 0, 0, 0, 0, 0),
    tone(Wave::saw, 2600, 150, 330, 0.3f, 0.4f, 0, 0, 0, 0.25f, 5200, 8),
    tone(Wave::sine, 120, 30, 330, 0.75f, 0.7f, 0, 0, 0, 0, 0, 0),
    noise(520, 0.14f, Color::white, FilterType::bandpass, 3200, 700, 1.2f, 0, 0, 0, 0.3f),
    tone(Wave::sine, 1480, 1390, 820, 0.07f, 0, 0, 2, 0, 0.35f, 0, 0),
    tone(Wave::sine, 2230, 2120, 620, 0.045f, 0, 0, 2, 0, 0.35f, 0, 0),
};

inline constexpr SoundVoice kRailHum[] = {
    tone(Wave::sine, 100, 0, 1300, 0.22f, 0, 0, 5, 1290, 0, 0, 0),
    tone(Wave::triangle, 200, 0, 1300, 0.12f, 0, 0, 5, 1290, 0, 0, 5),
    tone(Wave::sine, 600, 0, 1300, 0.03f, 0, 0, 5, 1290, 0, 0, 7),
};

inline constexpr SoundVoice kRailLoad[] = {
    tone(Wave::sine, 1150, 0, 80, 0.1f, 0, 20, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3174, 0, 56, 0.06f, 0, 20, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6210, 0, 36, 0.035f, 0, 20, 0, 0, 0, 0, 0),
    noise(5, 0.14f, Color::white, FilterType::highpass, 2500, 0, 0, 20, 0, 0, 0),
    noise(110, 0.1f, Color::white, FilterType::bandpass, 1500, 800, 1, 40, 0, 0, 0),
    tone(Wave::sine, 1700, 0, 50, 0.06f, 0, 300, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4692, 0, 35, 0.036f, 0, 300, 0, 0, 0, 0, 0),
    tone(Wave::sine, 9180, 0, 22, 0.021f, 0, 300, 0, 0, 0, 0, 0),
    noise(5, 0.084f, Color::white, FilterType::highpass, 2500, 0, 0, 300, 0, 0, 0),
    noise(90, 0.1f, Color::white, FilterType::bandpass, 900, 1700, 1, 520, 0, 0, 0),
    tone(Wave::sine, 1320, 0, 80, 0.13f, 0, 610, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3643, 0, 56, 0.078f, 0, 610, 0, 0, 0, 0, 0),
    tone(Wave::sine, 7128, 0, 36, 0.0455f, 0, 610, 0, 0, 0, 0, 0),
    noise(5, 0.182f, Color::white, FilterType::highpass, 2500, 0, 0, 610, 0, 0, 0),
    tone(Wave::sine, 140, 80, 60, 0.2f, 0, 610, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kRoomCharge[] = {
    tone(Wave::saw, 52, 310, 820, 0.28f, 0.5f, 0, 520, 250, 0, 2400, 16),
    noise(820, 0.24f, Color::white, FilterType::bandpass, 320, 2800, 2, 0, 520, 250, 0),
    tone(Wave::triangle, 104, 620, 820, 0.12f, 0, 0, 560, 220, 0, 0, 0),
    tone(Wave::sine, 150, 30, 480, 0.8f, 0.8f, 830, 0, 0, 0, 0, 0),
    noise(420, 0.5f, Color::pink, FilterType::lowpass, 5200, 220, 0, 830, 0, 0, 0.35f),
    tone(Wave::triangle, 420, 90, 380, 0.25f, 0.3f, 830, 0, 0, 0, 0, 20),
};

inline constexpr SoundVoice kRoomFire[] = {
    noise(50, 0.4f, Color::white, FilterType::lowpass, 9000, 1800, 0, 0, 0, 0, 0),
    tone(Wave::sine, 150, 30, 480, 0.8f, 0.8f, 0, 0, 0, 0, 0, 0),
    noise(420, 0.5f, Color::pink, FilterType::lowpass, 5200, 220, 0, 0, 0, 0, 0.35f),
    tone(Wave::triangle, 420, 90, 380, 0.25f, 0.3f, 0, 0, 0, 0, 0, 20),
    noise(500, 0.2f, Color::pink, FilterType::bandpass, 400, 1500, 3, 0, 20, 0, 0),
};

inline constexpr SoundVoice kRoomFly[] = {
    tone(Wave::saw, 66, 0, 1300, 0.25f, 0.4f, 0, 5, 1290, 0, 700, 26),
    tone(Wave::triangle, 99, 0, 1300, 0.14f, 0, 0, 5, 1290, 0, 0, 19),
    noise(1300, 0.18f, Color::pink, FilterType::bandpass, 480, 0, 4, 0, 5, 1290, 0),
    noise(1300, 0.05f, Color::white, FilterType::bandpass, 2700, 0, 3, 0, 5, 1290, 0),
};

inline constexpr SoundVoice kRoomIdle[] = {
    tone(Wave::saw, 66, 0, 1300, 0.25f, 0.4f, 0, 5, 1290, 0, 700, 26),
    tone(Wave::triangle, 99, 0, 1300, 0.14f, 0, 0, 5, 1290, 0, 0, 19),
    noise(1300, 0.18f, Color::pink, FilterType::bandpass, 480, 0, 4, 0, 5, 1290, 0),
};

inline constexpr SoundVoice kRoomBurst[] = {
    noise(90, 0.6f, Color::white, FilterType::lowpass, 10000, 1600, 0, 0, 0, 0, 0),
    noise(1300, 0.6f, Color::pink, FilterType::lowpass, 3000, 90, 0, 0, 0, 0, 0.4f),
    tone(Wave::sine, 64, 21, 900, 0.9f, 0.8f, 0, 0, 0, 0, 0, 0),
    tone(Wave::triangle, 330, 60, 700, 0.3f, 0.3f, 0, 0, 0, 0, 0, 30),
    noise(900, 0.16f, Color::white, FilterType::bandpass, 900, 250, 5, 0, 0, 0, 0),
};

inline constexpr SoundVoice kGrenadePin[] = {
    tone(Wave::sine, 2600, 0, 40, 0.12f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 7176, 0, 28, 0.072f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 14040, 0, 18, 0.042f, 0, 0, 0, 0, 0, 0, 0),
    noise(5, 0.168f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    noise(60, 0.12f, Color::white, FilterType::bandpass, 2400, 3400, 1, 30, 0, 0, 0),
    noise(330, 0.16f, Color::white, FilterType::highpass, 3200, 0, 0, 100, 30, 120, 0),
};

inline constexpr SoundVoice kGrenadeFuse[] = {
    noise(1100, 0.2f, Color::white, FilterType::highpass, 3600, 0, 0, 0, 5, 1090, 0),
    noise(1100, 0.12f, Color::white, FilterType::bandpass, 1700, 0, 2, 0, 5, 1090, 0),
    noise(9, 0.16f, Color::white, FilterType::highpass, 2500, 0, 0, 90, 0, 0, 0),
    noise(9, 0.16f, Color::white, FilterType::highpass, 2500, 0, 0, 258, 0, 0, 0),
    noise(9, 0.16f, Color::white, FilterType::highpass, 2500, 0, 0, 368, 0, 0, 0),
    noise(9, 0.16f, Color::white, FilterType::highpass, 2500, 0, 0, 540, 0, 0, 0),
    noise(9, 0.16f, Color::white, FilterType::highpass, 2500, 0, 0, 654, 0, 0, 0),
    noise(9, 0.16f, Color::white, FilterType::highpass, 2500, 0, 0, 830, 0, 0, 0),
};

inline constexpr SoundVoice kGrenadeThrow[] = {
    noise(210, 0.3f, Color::pink, FilterType::bandpass, 520, 1500, 1.4f, 0, 70, 20, 0),
    noise(60, 0.05f, Color::white, FilterType::bandpass, 1200, 700, 1, 0, 0, 0, 0),
};

inline constexpr SoundVoice kAxeSwing[] = {
    noise(230, 0.35f, Color::pink, FilterType::bandpass, 420, 1250, 1.3f, 0, 80, 25, 0),
    noise(200, 0.12f, Color::brown, FilterType::lowpass, 400, 0, 0, 0, 70, 0, 0),
};

inline constexpr SoundVoice kAxeHitBody[] = {
    tone(Wave::sine, 150, 58, 95, 0.6f, 0.4f, 0, 0, 0, 0, 0, 0),
    noise(75, 0.4f, Color::pink, FilterType::lowpass, 1300, 300, 0, 0, 0, 0, 0),
    noise(50, 0.12f, Color::white, FilterType::bandpass, 2300, 1100, 1.4f, 8, 0, 0, 0),
};

inline constexpr SoundVoice kAxeHitWall[] = {
    tone(Wave::sine, 1180, 0, 200, 0.2f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3257, 0, 140, 0.12f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6372, 0, 90, 0.07f, 0, 0, 0, 0, 0, 0, 0),
    noise(5, 0.28f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1630, 0, 150, 0.1f, 0, 3, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4499, 0, 105, 0.06f, 0, 3, 0, 0, 0, 0, 0),
    tone(Wave::sine, 8802, 0, 68, 0.035f, 0, 3, 0, 0, 0, 0, 0),
    noise(5, 0.14f, Color::white, FilterType::highpass, 2500, 0, 0, 3, 0, 0, 0),
    noise(20, 0.4f, Color::white, FilterType::lowpass, 5000, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 170, 90, 45, 0.35f, 0, 0, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kSawRun[] = {
    tone(Wave::saw, 112, 0, 900, 0.3f, 0.7f, 0, 5, 890, 0, 2600, 16),
    tone(Wave::square, 224, 0, 900, 0.12f, 0.4f, 0, 5, 890, 0, 3500, 11),
    noise(900, 0.14f, Color::white, FilterType::bandpass, 2900, 0, 1.2f, 0, 5, 890, 0),
    noise(900, 0.16f, Color::brown, FilterType::lowpass, 500, 0, 0, 0, 5, 890, 0),
};

inline constexpr SoundVoice kSawBite[] = {
    tone(Wave::saw, 96, 74, 230, 0.4f, 0.95f, 0, 0, 100, 0, 3400, 24),
    noise(200, 0.4f, Color::white, FilterType::bandpass, 2100, 1300, 1, 0, 0, 70, 0),
    noise(120, 0.25f, Color::pink, FilterType::lowpass, 900, 300, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kNoAmmo[] = {
    tone(Wave::sine, 1500, 0, 35, 0.12f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4140, 0, 24, 0.072f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 8100, 0, 16, 0.042f, 0, 0, 0, 0, 0, 0, 0),
    noise(5, 0.168f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 260, 150, 25, 0.2f, 0, 0, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kWeaponChange[] = {
    noise(130, 0.16f, Color::pink, FilterType::bandpass, 750, 1500, 1, 0, 35, 0, 0),
    tone(Wave::sine, 1350, 0, 55, 0.07f, 0, 120, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3726, 0, 38, 0.042f, 0, 120, 0, 0, 0, 0, 0),
    tone(Wave::sine, 7290, 0, 25, 0.0245f, 0, 120, 0, 0, 0, 0, 0),
    noise(5, 0.098f, Color::white, FilterType::highpass, 2500, 0, 0, 120, 0, 0, 0),
    tone(Wave::sine, 190, 120, 45, 0.15f, 0, 120, 0, 0, 0, 0, 0),
};

inline constexpr SoundVoice kWeaponTaken[] = {
    tone(Wave::sine, 170, 90, 60, 0.3f, 0, 0, 0, 0, 0, 0, 0),
    noise(60, 0.15f, Color::white, FilterType::bandpass, 1300, 700, 1, 0, 0, 0, 0),
    tone(Wave::sine, 1250, 0, 70, 0.09f, 0, 40, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3450, 0, 49, 0.054f, 0, 40, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6750, 0, 32, 0.0315f, 0, 40, 0, 0, 0, 0, 0),
    noise(5, 0.126f, Color::white, FilterType::highpass, 2500, 0, 0, 40, 0, 0, 0),
    noise(60, 0.1f, Color::white, FilterType::bandpass, 1000, 2100, 1, 150, 0, 0, 0),
    tone(Wave::sine, 1700, 0, 70, 0.13f, 0, 205, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4692, 0, 49, 0.078f, 0, 205, 0, 0, 0, 0, 0),
    tone(Wave::sine, 9180, 0, 32, 0.0455f, 0, 205, 0, 0, 0, 0, 0),
    noise(5, 0.182f, Color::white, FilterType::highpass, 2500, 0, 0, 205, 0, 0, 0),
};

inline constexpr SoundVoice kAmmoTaken[] = {
    tone(Wave::sine, 300, 190, 45, 0.35f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 520, 0, 35, 0.12f, 0, 0, 0, 0, 0, 0, 0),
    noise(40, 0.2f, Color::white, FilterType::lowpass, 1800, 600, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2500, 0, 35, 0.05f, 0, 55, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6900, 0, 24, 0.03f, 0, 55, 0, 0, 0, 0, 0),
    tone(Wave::sine, 13500, 0, 16, 0.0175f, 0, 55, 0, 0, 0, 0, 0),
    noise(5, 0.07f, Color::white, FilterType::highpass, 2500, 0, 0, 55, 0, 0, 0),
    tone(Wave::sine, 3100, 0, 30, 0.04f, 0, 82, 0, 0, 0, 0, 0),
    tone(Wave::sine, 8556, 0, 21, 0.024f, 0, 82, 0, 0, 0, 0, 0),
    tone(Wave::sine, 16740, 0, 14, 0.014f, 0, 82, 0, 0, 0, 0, 0),
    noise(5, 0.056f, Color::white, FilterType::highpass, 2500, 0, 0, 82, 0, 0, 0),
    tone(Wave::sine, 2200, 0, 35, 0.035f, 0, 112, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6072, 0, 24, 0.021f, 0, 112, 0, 0, 0, 0, 0),
    tone(Wave::sine, 11880, 0, 16, 0.0123f, 0, 112, 0, 0, 0, 0, 0),
    noise(5, 0.049f, Color::white, FilterType::highpass, 2500, 0, 0, 112, 0, 0, 0),
};

}  // namespace ge::classic::own_voices
