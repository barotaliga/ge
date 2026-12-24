// The voices of our own powers (own_sounds.hpp; the bank's rows name them): taken, spent on a blow,
// and about to end. Each sounds as the thing it is (content/models/powers): a sledge rings on an
// anvil, a shield takes a knock, a cloak is all breath, a diver's helmet bubbles. All that make a
// player more share one thing, the breath in (`rise`) that a fire takes when it catches; all that
// are about to leave share the same breath going out, so nobody has to learn eleven warnings.
//
// ge:summary The voices of our own powers: taken, a blow, a hit turned away, about to end
// ge:keywords own-sounds power-up quad ward veil suit haste regen flight door cr_items-se voices
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "shooters_edge/classic/own_sounds_voices.hpp"

namespace ge::classic::own_voices {

// The fire catching, `ms` long, from `at`.
constexpr SoundVoice rise(float ms, float volume, float at) {
  return noise(ms, volume, Color::pink, FilterType::bandpass, 320, 2600, 0.9f, at, ms * 0.55f,
               ms * 0.1f, 0.15f);
}
// The fire dying, the same the other way.
constexpr SoundVoice fall(float ms, float volume, float at) {
  return noise(ms, volume, Color::pink, FilterType::bandpass, 2200, 260, 0.9f, at, ms * 0.12f,
               ms * 0.2f, 0.15f);
}

// The sledge: swung up, and brought down on an anvil that rings.
inline constexpr SoundVoice kDamageTaken[] = {
    rise(330, 0.55f, 0),
    tone(Wave::sine, 120, 38, 420, 0.6f, 0.5f, 300, 0, 0, 0.1f, 0, 0),
    noise(12, 0.5f, Color::white, FilterType::highpass, 1500, 0, 0, 300, 0, 0, 0.1f),
    tone(Wave::sine, 523, 0, 900, 0.16f, 0, 300, 0, 0, 0.3f, 0, 0),
    tone(Wave::sine, 1387, 0, 620, 0.1f, 0, 300, 0, 0, 0.3f, 0, 0),
    tone(Wave::sine, 2713, 0, 380, 0.05f, 0, 300, 0, 0, 0.3f, 0, 0),
    tone(Wave::saw, 55, 52, 800, 0.16f, 0.4f, 320, 40, 200, 0, 420, 0),
};
inline constexpr SoundVoice kDamageEnding[] = {
    tone(Wave::sine, 523, 494, 420, 0.24f, 0, 0, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1387, 1310, 260, 0.12f, 0, 0, 0, 0, 0.2f, 0, 0),
    fall(620, 0.45f, 60),
    tone(Wave::saw, 55, 34, 600, 0.2f, 0.3f, 40, 20, 100, 0, 380, 0),
};
// Under every shot he fires: short, low and iron, out of the way of the shot's own crack.
inline constexpr SoundVoice kDamageBlow[] = {
    tone(Wave::sine, 105, 41, 210, 0.65f, 0.6f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 523, 0, 240, 0.16f, 0, 4, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 1387, 0, 150, 0.08f, 0, 4, 0, 0, 0.1f, 0, 0),
    noise(120, 0.3f, Color::pink, FilterType::lowpass, 900, 200, 0, 0, 0, 0, 0),
};

// The ward: a big boarded shield set down before him, its iron rim humming after.
inline constexpr SoundVoice kWardTaken[] = {
    rise(260, 0.45f, 0),
    noise(90, 0.6f, Color::brown, FilterType::lowpass, 700, 180, 0, 240, 0, 0, 0.1f),
    tone(Wave::sine, 176, 131, 260, 0.45f, 0.3f, 240, 0, 0, 0.1f, 0, 0),
    tone(Wave::triangle, 196, 0, 900, 0.2f, 0, 260, 30, 260, 0.25f, 1500, -4),
    tone(Wave::triangle, 294, 0, 860, 0.15f, 0, 260, 60, 240, 0.25f, 1500, 4),
    tone(Wave::triangle, 392, 0, 800, 0.1f, 0, 260, 90, 200, 0.25f, 1800, 0),
};
inline constexpr SoundVoice kWardEnding[] = {
    tone(Wave::triangle, 294, 277, 360, 0.24f, 0, 0, 10, 90, 0.2f, 1400, 0),
    tone(Wave::triangle, 196, 156, 640, 0.24f, 0, 120, 20, 160, 0.2f, 1200, 0),
    fall(560, 0.4f, 90),
};
// What strikes it stops dead: a knock on wood, and the rim answering.
inline constexpr SoundVoice kWardTurned[] = {
    noise(6, 0.45f, Color::white, FilterType::highpass, 1400, 0, 0, 0, 0, 0, 0),
    noise(70, 0.5f, Color::brown, FilterType::bandpass, 420, 240, 1.2f, 0, 0, 0, 0),
    tone(Wave::sine, 231, 184, 120, 0.4f, 0.2f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1174, 0, 260, 0.1f, 0, 6, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1986, 0, 170, 0.05f, 0, 6, 0, 0, 0.2f, 0, 0),
};

// The veil: cloth thrown round the shoulders, and then only a breath where he was.
inline constexpr SoundVoice kVeilTaken[] = {
    noise(240, 0.5f, Color::pink, FilterType::bandpass, 500, 1900, 1.2f, 0, 90, 20, 0),
    noise(180, 0.32f, Color::pink, FilterType::bandpass, 1600, 600, 1.4f, 190, 40, 10, 0.1f),
    noise(760, 0.3f, Color::white, FilterType::bandpass, 1200, 4200, 3, 300, 420, 40, 0.4f),
    tone(Wave::sine, 660, 1320, 700, 0.07f, 0, 320, 260, 40, 0.5f, 0, -8),
    tone(Wave::sine, 666, 1340, 700, 0.07f, 0, 320, 260, 40, 0.5f, 0, 8),
};
inline constexpr SoundVoice kVeilEnding[] = {
    tone(Wave::sine, 1320, 660, 560, 0.12f, 0, 0, 120, 40, 0.4f, 0, -8),
    tone(Wave::sine, 1340, 666, 560, 0.12f, 0, 0, 120, 40, 0.4f, 0, 8),
    fall(520, 0.5f, 80),
};
// He is there after all: a breath drawn and let go, close by.
inline constexpr SoundVoice kVeilBreath[] = {
    noise(520, 0.4f, Color::pink, FilterType::bandpass, 700, 1500, 2.5f, 0, 330, 40, 0.25f),
    noise(760, 0.45f, Color::pink, FilterType::bandpass, 1100, 420, 2.2f, 620, 140, 120, 0.25f),
};

// The diver's helmet: screwed down, its valve let go, and the air bubbling by.
inline constexpr SoundVoice kSuitTaken[] = {
    noise(8, 0.35f, Color::white, FilterType::highpass, 1500, 0, 0, 0, 0, 0, 0.1f),
    tone(Wave::sine, 740, 0, 260, 0.16f, 0, 0, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1130, 0, 180, 0.1f, 0, 0, 0, 0, 0.2f, 0, 0),
    noise(420, 0.42f, Color::white, FilterType::bandpass, 3600, 2300, 1.2f, 130, 25, 120, 0),
    tone(Wave::sine, 310, 540, 70, 0.3f, 0, 470, 8, 0, 0.1f, 0, 0),
    tone(Wave::sine, 380, 690, 60, 0.26f, 0, 570, 8, 0, 0.1f, 0, 0),
    tone(Wave::sine, 290, 500, 75, 0.28f, 0, 640, 8, 0, 0.1f, 0, 0),
    tone(Wave::sine, 450, 820, 55, 0.2f, 0, 745, 8, 0, 0.1f, 0, 0),
};
// The last of the air: a thin hiss, and three bubbles, each smaller.
inline constexpr SoundVoice kSuitEnding[] = {
    noise(480, 0.34f, Color::white, FilterType::bandpass, 2900, 4300, 1.5f, 0, 20, 120, 0),
    tone(Wave::sine, 300, 520, 90, 0.36f, 0, 180, 8, 0, 0.1f, 0, 0),
    tone(Wave::sine, 390, 700, 75, 0.28f, 0, 360, 8, 0, 0.1f, 0, 0),
    tone(Wave::sine, 520, 940, 60, 0.2f, 0, 520, 8, 0, 0.1f, 0, 0),
};

// The boots: a spur spun up, its wheel ticking faster than can be counted, and off.
inline constexpr SoundVoice kHasteTaken[] = {
    tone(Wave::sine, 2380, 0, 60, 0.16f, 0, 0, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 2520, 0, 60, 0.16f, 0, 120, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 2660, 0, 55, 0.16f, 0, 210, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 2820, 0, 50, 0.16f, 0, 278, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 2980, 0, 45, 0.16f, 0, 330, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 3160, 0, 45, 0.16f, 0, 370, 0, 0, 0.1f, 0, 0),
    tone(Wave::triangle, 220, 880, 520, 0.18f, 0, 0, 300, 40, 0.1f, 2600, 0),
    noise(460, 0.55f, Color::pink, FilterType::bandpass, 500, 3800, 1, 260, 170, 0, 0.15f),
};

// The dripping flask: drops of the ember's warmth, one after another, each a step up.
inline constexpr SoundVoice kRegenTaken[] = {
    tone(Wave::sine, 360, 720, 60, 0.34f, 0, 0, 0, 0, 0.1f, 0, 0),
    noise(7, 0.12f, Color::white, FilterType::highpass, 2000, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 520, 880, 80, 0.26f, 0, 230, 5, 0, 0.3f, 0, 0),
    tone(Wave::sine, 620, 1050, 80, 0.26f, 0, 410, 5, 0, 0.3f, 0, 0),
    tone(Wave::sine, 780, 1320, 80, 0.26f, 0, 590, 5, 0, 0.3f, 0, 0),
    tone(Wave::triangle, 196, 220, 900, 0.16f, 0, 160, 260, 160, 0.1f, 1200, -4),
    tone(Wave::triangle, 294, 330, 860, 0.12f, 0, 200, 280, 160, 0.1f, 1500, 4),
};
// One drop of it, once a second while it heals.
inline constexpr SoundVoice kRegenDrop[] = {
    tone(Wave::sine, 520, 880, 90, 0.4f, 0, 0, 5, 0, 0.2f, 0, 0),
    tone(Wave::triangle, 262, 294, 230, 0.2f, 0, 30, 60, 20, 0.1f, 1300, 0),
    noise(200, 0.16f, Color::pink, FilterType::lowpass, 500, 1500, 0, 20, 70, 0, 0),
};

// The balloon: its burner opened, and roaring for as long as he flies (the game plays one file for
// both, so it goes round).
inline constexpr SoundVoice kFlightRun[] = {
    noise(2600, 0.6f, Color::brown, FilterType::lowpass, 900, 0, 0, 0, 5, 2590, 0),
    noise(2600, 0.2f, Color::pink, FilterType::bandpass, 1700, 0, 0.8f, 0, 5, 2590, 0),
    noise(900, 0.22f, Color::pink, FilterType::bandpass, 700, 1500, 1, 500, 450, 0, 0),
    noise(800, 0.18f, Color::pink, FilterType::bandpass, 1400, 600, 1, 1450, 380, 0, 0),
    tone(Wave::triangle, 98, 0, 2600, 0.1f, 0, 0, 5, 2590, 0, 700, 0),
    tone(Wave::triangle, 147, 0, 2600, 0.07f, 0, 0, 5, 2590, 0, 700, 3),
};

// Put in the bag for later: a strap, a latch.
inline constexpr SoundVoice kCarryTaken[] = {
    noise(130, 0.45f, Color::pink, FilterType::bandpass, 450, 1000, 1.6f, 0, 70, 20, 0),
    tone(Wave::sine, 190, 120, 90, 0.35f, 0.2f, 120, 0, 0, 0, 0, 0),
    tone(Wave::sine, 980, 0, 90, 0.2f, 0, 210, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 2610, 0, 60, 0.1f, 0, 210, 0, 0, 0.1f, 0, 0),
    noise(6, 0.35f, Color::white, FilterType::highpass, 2300, 0, 0, 210, 0, 0, 0),
};
// The surgeon's box: its hasp thrown, and all of the flask at once.
inline constexpr SoundVoice kCaseUsed[] = {
    noise(6, 0.35f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 980, 0, 90, 0.2f, 0, 0, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 360, 720, 60, 0.32f, 0, 110, 0, 0, 0, 0, 0),
    noise(560, 0.42f, Color::pink, FilterType::lowpass, 350, 2100, 0, 150, 160, 0, 0.1f),
    tone(Wave::triangle, 196, 262, 560, 0.18f, 0, 150, 120, 60, 0.1f, 1200, 0),
    tone(Wave::triangle, 294, 392, 520, 0.13f, 0, 190, 120, 60, 0.1f, 1500, 4),
};

// Any of them gone, where a game has one sound for all.
inline constexpr SoundVoice kPowerGone[] = {
    fall(700, 0.6f, 0),
    tone(Wave::triangle, 392, 196, 620, 0.2f, 0, 0, 20, 60, 0.2f, 1300, 0),
    tone(Wave::sine, 98, 49, 420, 0.3f, 0.2f, 180, 20, 0, 0, 0, 0),
};

// The two guards (content/models/gear), a fire screen and an iron parasol: folded iron set down,
// and the cell's lamp on it lit or let go out.
inline constexpr SoundVoice kGuardTaken[] = {
    tone(Wave::sine, 294, 0, 420, 0.2f, 0, 0, 0, 0, 0.15f, 0, 0),
    tone(Wave::sine, 811, 0, 260, 0.12f, 0, 0, 0, 0, 0.15f, 0, 0),
    noise(70, 0.5f, Color::pink, FilterType::bandpass, 900, 400, 0.9f, 0, 0, 0, 0.1f),
    noise(240, 0.3f, Color::white, FilterType::bandpass, 3200, 2100, 2.2f, 90, 40, 60, 0.1f),
    tone(Wave::sine, 349, 0, 380, 0.17f, 0, 330, 0, 0, 0.15f, 0, 0),
    tone(Wave::sine, 967, 0, 220, 0.1f, 0, 330, 0, 0, 0.15f, 0, 0),
    noise(60, 0.45f, Color::brown, FilterType::lowpass, 800, 250, 0, 330, 0, 0, 0.1f),
};
inline constexpr SoundVoice kGuardLit[] = {
    noise(6, 0.35f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    rise(300, 0.5f, 20),
    tone(Wave::saw, 58, 116, 620, 0.16f, 0.3f, 60, 180, 120, 0.1f, 900, 0),
    tone(Wave::triangle, 440, 587, 560, 0.13f, 0, 120, 120, 120, 0.2f, 1900, 5),
};
inline constexpr SoundVoice kGuardOut[] = {
    noise(6, 0.35f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    fall(420, 0.45f, 20),
    tone(Wave::saw, 110, 46, 520, 0.16f, 0.3f, 20, 10, 60, 0.1f, 700, 0),
    tone(Wave::triangle, 587, 294, 420, 0.12f, 0, 20, 10, 40, 0.2f, 1600, 5),
};

}  // namespace ge::classic::own_voices
