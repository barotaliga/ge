// The voices of our own armour and health as they are taken (own_sounds.hpp; the bank's rows name
// them). They sound as what the models are (content/models/vitals): an ember kept warm behind
// glass, iron and leather. Health breathes and armour rings, so one is told from the other without
// a look, and a kind's steps are told by length and depth.
//
// ge:summary The voices of our own armour and health picked up: ember, breath, iron and leather
// ge:keywords own-sounds pickup-sound health armour shard mega cr_items-se item-taken voices
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "shooters_edge/classic/own_sounds_voices.hpp"

namespace ge::classic::own_voices {

// What the health burns in is a flask with a stopper: each taken up is the stopper out, then the
// ember's warm breath, longer and deeper as there is more of it.
inline constexpr SoundVoice kHealthSmallTaken[] = {
    tone(Wave::sine, 640, 1180, 42, 0.17f, 0, 0, 0, 0, 0, 0, 0),
    noise(5, 0.09f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2890, 0, 60, 0.04f, 0, 14, 0, 0, 0, 0, 0),
    noise(210, 0.5f, Color::pink, FilterType::bandpass, 800, 2300, 1, 28, 45, 0, 0),
    tone(Wave::triangle, 392, 440, 210, 0.26f, 0, 36, 30, 0, 0, 1800, 0),
};

inline constexpr SoundVoice kHealthTaken[] = {
    tone(Wave::sine, 470, 900, 50, 0.24f, 0, 0, 0, 0, 0, 0, 0),
    noise(6, 0.1f, Color::white, FilterType::highpass, 2200, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2130, 0, 90, 0.045f, 0, 16, 0, 0, 0, 0, 0),
    tone(Wave::sine, 5710, 0, 55, 0.02f, 0, 16, 0, 0, 0, 0, 0),
    noise(330, 0.42f, Color::pink, FilterType::lowpass, 450, 1700, 0, 40, 80, 0, 0.04f),
    tone(Wave::triangle, 262, 294, 340, 0.2f, 0, 55, 55, 0, 0.04f, 1400, 0),
    tone(Wave::triangle, 392, 440, 300, 0.15f, 0, 85, 55, 0, 0.04f, 1600, 4),
};

inline constexpr SoundVoice kHealthLargeTaken[] = {
    tone(Wave::sine, 360, 720, 60, 0.32f, 0, 0, 0, 0, 0, 0, 0),
    noise(7, 0.11f, Color::white, FilterType::highpass, 1900, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1610, 0, 120, 0.05f, 0, 18, 0, 0, 0, 0, 0),
    tone(Wave::sine, 4330, 0, 70, 0.022f, 0, 18, 0, 0, 0, 0, 0),
    noise(460, 0.42f, Color::pink, FilterType::lowpass, 350, 1900, 0, 40, 130, 0, 0.08f),
    tone(Wave::triangle, 196, 220, 420, 0.15f, 0, 55, 80, 0, 0.08f, 1200, 0),
    tone(Wave::triangle, 294, 330, 380, 0.11f, 0, 95, 80, 0, 0.08f, 1400, 4),
    tone(Wave::triangle, 392, 440, 330, 0.07f, 0, 145, 80, 0, 0.08f, 1700, -4),
};

inline constexpr SoundVoice kHealthMegaTaken[] = {
    tone(Wave::sine, 96, 48, 130, 0.5f, 0.3f, 0, 0, 0, 0, 0, 0),  // a heart: two beats
    tone(Wave::sine, 84, 44, 160, 0.42f, 0.3f, 190, 0, 0, 0, 0, 0),
    noise(700, 0.4f, Color::pink, FilterType::lowpass, 250, 2400, 0, 60, 330, 0, 0.3f),
    tone(Wave::triangle, 147, 165, 760, 0.14f, 0, 80, 220, 60, 0.3f, 1000, 0),
    tone(Wave::triangle, 220, 247, 700, 0.12f, 0, 160, 220, 60, 0.3f, 1200, 5),
    tone(Wave::triangle, 330, 370, 620, 0.09f, 0, 250, 200, 60, 0.3f, 1500, -5),
    tone(Wave::sine, 1240, 0, 260, 0.03f, 0, 400, 30, 0, 0.3f, 0, 0),
    tone(Wave::sine, 3350, 0, 160, 0.014f, 0, 400, 20, 0, 0.3f, 0, 0),
};

// The armour is iron on leather: a scrap of plate clinks, a whole one is lifted and buckled on.
inline constexpr SoundVoice kArmourShardTaken[] = {
    tone(Wave::sine, 1870, 0, 80, 0.14f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3110, 0, 60, 0.08f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 5290, 0, 38, 0.045f, 0, 0, 0, 0, 0, 0, 0),
    noise(6, 0.17f, Color::white, FilterType::highpass, 2500, 0, 0, 0, 0, 0, 0),
    noise(60, 0.07f, Color::pink, FilterType::bandpass, 900, 1500, 1, 20, 10, 0, 0),
    tone(Wave::sine, 2240, 0, 70, 0.11f, 0, 66, 0, 0, 0, 0, 0),
    tone(Wave::sine, 3740, 0, 50, 0.065f, 0, 66, 0, 0, 0, 0, 0),
    noise(5, 0.09f, Color::white, FilterType::highpass, 2500, 0, 0, 66, 0, 0, 0),
};

inline constexpr SoundVoice kArmourTaken[] = {
    tone(Wave::sine, 150, 78, 80, 0.4f, 0.2f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 610, 0, 190, 0.12f, 0, 0, 0, 0, 0.03f, 0, 0),
    tone(Wave::sine, 1015, 0, 150, 0.085f, 0, 0, 0, 0, 0.03f, 0, 0),
    tone(Wave::sine, 1688, 0, 110, 0.055f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2790, 0, 70, 0.035f, 0, 0, 0, 0, 0, 0, 0),
    noise(8, 0.2f, Color::white, FilterType::highpass, 1800, 0, 0, 0, 0, 0, 0),
    noise(150, 0.42f, Color::pink, FilterType::bandpass, 500, 1150, 1.5f, 90, 35, 0, 0),  // leather
    tone(Wave::sine, 1420, 0, 60, 0.24f, 0, 245, 0, 0, 0, 0, 0),  // the buckle
    tone(Wave::sine, 3830, 0, 42, 0.13f, 0, 245, 0, 0, 0, 0, 0),
    noise(6, 0.3f, Color::white, FilterType::highpass, 2500, 0, 0, 245, 0, 0, 0),
    noise(40, 0.2f, Color::white, FilterType::lowpass, 1500, 500, 0, 250, 0, 0, 0),
};

}  // namespace ge::classic::own_voices
