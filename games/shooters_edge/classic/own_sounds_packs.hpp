// The voices of our own weapons and powers that only a mission pack plays (own_sounds.hpp; the
// bank's rows name them), written as the first sets' are: each sounds as the thing it is.
//
// - THE RICOCHET GUN: a coil wound and let go, a lit bolt that rings on whatever it skips off.
// - THE PULSE CANNON: a horseshoe magnet that heaves a dark ball: more felt than heard, no crack.
// - THE MINE LAUNCHER and THE PLANTED CHARGE: a steel bow, iron that bites, clockwork that runs.
// - THE SPOILS (content/models/spoils): a power taken is a fire catching (`rise`), as every power's
//   is; a helper called is a horn, a hawk's bell or a hive; a trait buckled on is leather and iron.
//
// ge:summary The voices of our own mission pack weapons, powers, helpers and traits
// ge:keywords own-sounds mission-pack ricochet pulse mine charge horn hawk hive trait cr_items-se
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include "shooters_edge/classic/own_sounds_powers.hpp"
#include "shooters_edge/classic/own_sounds_voices.hpp"

namespace ge::classic::own_voices {

// The coil let go: a dull knock, wire that rings upward, the bolt's own heat behind it.
inline constexpr SoundVoice kRicochetFire[] = {
    tone(Wave::sine, 240, 96, 70, 0.4f, 0.3f, 0, 0, 0, 0, 0, 0),
    noise(40, 0.34f, Color::white, FilterType::bandpass, 2600, 1300, 1, 0, 0, 0, 0),
    tone(Wave::saw, 410, 980, 150, 0.16f, 0.2f, 4, 4, 0, 0.1f, 3200, -6),
    tone(Wave::triangle, 822, 1980, 170, 0.12f, 0, 4, 4, 0, 0.1f, 0, 6),
    noise(190, 0.14f, Color::pink, FilterType::bandpass, 1500, 3900, 1.6f, 10, 30, 0, 0.1f),
};
// The bolt off a wall: a small bell struck hard, and gone somewhere else.
inline constexpr SoundVoice kRicochetSkip[] = {
    noise(7, 0.4f, Color::white, FilterType::highpass, 2600, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1720, 1610, 240, 0.24f, 0, 0, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 4040, 3780, 150, 0.12f, 0, 0, 0, 0, 0.2f, 0, 0),
    noise(170, 0.16f, Color::white, FilterType::bandpass, 2300, 5200, 3, 6, 20, 0, 0),
};

// The poles let the ball go: the air pulled in, and one slow heave out of the iron.
inline constexpr SoundVoice kPulseFire[] = {
    noise(70, 0.3f, Color::pink, FilterType::bandpass, 300, 1100, 1.2f, 0, 60, 0, 0),
    tone(Wave::sine, 176, 34, 420, 0.75f, 0.7f, 50, 3, 0, 0.1f, 0, 0),
    tone(Wave::triangle, 262, 58, 300, 0.24f, 0, 50, 3, 0, 0.1f, 1100, 0),
    noise(340, 0.32f, Color::brown, FilterType::lowpass, 1500, 160, 0, 50, 4, 0, 0.2f),
    tone(Wave::sine, 587, 494, 380, 0.05f, 0, 90, 20, 40, 0.3f, 0, -7),
    tone(Wave::sine, 591, 499, 380, 0.05f, 0, 90, 20, 40, 0.3f, 0, 7),
};
// It bursts: everything near is drawn in a moment, then thrown.
inline constexpr SoundVoice kPulseBurst[] = {
    noise(90, 0.26f, Color::pink, FilterType::bandpass, 400, 2400, 1.4f, 0, 80, 0, 0),
    tone(Wave::sine, 130, 27, 560, 0.8f, 0.85f, 70, 2, 0, 0.15f, 0, 0),
    noise(460, 0.55f, Color::brown, FilterType::lowpass, 2600, 140, 0, 70, 2, 0, 0.3f),
    noise(120, 0.25f, Color::white, FilterType::lowpass, 5200, 700, 0, 70, 0, 0, 0),
    tone(Wave::saw, 74, 31, 480, 0.18f, 0.4f, 80, 10, 40, 0.1f, 600, 0),
};
// The ball going by: two low tones a hair apart, so it throbs.
inline constexpr SoundVoice kPulseFly[] = {
    tone(Wave::saw, 82, 0, 1000, 0.2f, 0.3f, 0, 5, 990, 0, 620, 0),
    tone(Wave::saw, 86, 0, 1000, 0.2f, 0.3f, 0, 5, 990, 0, 620, 0),
    noise(1000, 0.14f, Color::pink, FilterType::bandpass, 760, 0, 1.4f, 0, 5, 990, 0),
};
// The magnet held ready.
inline constexpr SoundVoice kPulseIdle[] = {
    tone(Wave::triangle, 55, 0, 1200, 0.24f, 0.2f, 0, 5, 1190, 0, 500, 0),
    tone(Wave::sine, 110, 0, 1200, 0.1f, 0, 0, 5, 1190, 0, 0, 4),
    tone(Wave::sine, 587, 0, 1200, 0.014f, 0, 0, 5, 1190, 0, 0, -5),
};

// The bow snaps, and the next mine drops into the bed.
inline constexpr SoundVoice kMineLaunch[] = {
    noise(28, 0.4f, Color::white, FilterType::bandpass, 1500, 700, 1, 0, 0, 0, 0),
    tone(Wave::triangle, 340, 148, 130, 0.42f, 0.2f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 127, 58, 170, 0.45f, 0.4f, 0, 0, 0, 0, 0, 0),
    tone(Wave::saw, 196, 190, 220, 0.07f, 0, 6, 0, 0, 0.1f, 1500, 0),
    tone(Wave::sine, 470, 0, 110, 0.16f, 0, 260, 0, 0, 0, 0, 0),
    tone(Wave::sine, 1290, 0, 70, 0.08f, 0, 260, 0, 0, 0, 0, 0),
    noise(30, 0.2f, Color::pink, FilterType::lowpass, 1600, 500, 0, 260, 0, 0, 0),
};
// Its claws bite: one knock, three scrapes.
inline constexpr SoundVoice kMineStick[] = {
    noise(8, 0.4f, Color::white, FilterType::highpass, 1500, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 210, 118, 90, 0.42f, 0.3f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 830, 0, 120, 0.12f, 0, 0, 0, 0, 0.1f, 0, 0),
    noise(24, 0.26f, Color::white, FilterType::bandpass, 3100, 2300, 2, 50, 0, 0, 0),
    noise(24, 0.24f, Color::white, FilterType::bandpass, 2700, 2000, 2, 88, 0, 0, 0),
    noise(24, 0.22f, Color::white, FilterType::bandpass, 3400, 2500, 2, 130, 0, 0, 0),
};
// Into something soft.
inline constexpr SoundVoice kMineStickBody[] = {
    noise(80, 0.55f, Color::pink, FilterType::lowpass, 1100, 260, 0, 0, 0, 0, 0),
    tone(Wave::sine, 170, 74, 90, 0.4f, 0.3f, 0, 0, 0, 0, 0, 0),
    noise(90, 0.22f, Color::pink, FilterType::bandpass, 700, 380, 1.6f, 60, 20, 0, 0),
};
// Its lid springs open: it watches from now on.
inline constexpr SoundVoice kMineOpen[] = {
    noise(6, 0.34f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 620, 0, 90, 0.2f, 0, 0, 0, 0, 0, 0, 0),
    tone(Wave::triangle, 290, 720, 160, 0.16f, 0, 30, 20, 20, 0.1f, 2600, 0),
    noise(6, 0.3f, Color::white, FilterType::highpass, 2300, 0, 0, 200, 0, 0, 0),
    tone(Wave::sine, 930, 0, 110, 0.2f, 0, 200, 0, 0, 0.1f, 0, 0),
};
// Somebody stepped too near: its spring runs down, all at once. Told from every other sound here
// by how fast it goes: there is just time to jump.
inline constexpr SoundVoice kMineWarn[] = {
    tone(Wave::square, 1180, 0, 32, 0.24f, 0, 0, 0, 14, 0.1f, 3800, 0),
    tone(Wave::square, 1180, 0, 32, 0.25f, 0, 90, 0, 14, 0.1f, 3800, 0),
    tone(Wave::square, 1320, 0, 32, 0.26f, 0, 165, 0, 14, 0.1f, 4000, 0),
    tone(Wave::square, 1480, 0, 32, 0.27f, 0, 228, 0, 14, 0.1f, 4200, 0),
    tone(Wave::square, 1660, 0, 32, 0.28f, 0, 280, 0, 14, 0.1f, 4400, 0),
    tone(Wave::square, 1860, 0, 90, 0.28f, 0, 322, 0, 50, 0.1f, 4600, 0),
};
// The clockwork of one that hangs on a player: two ticks a second, for as long as it hangs.
inline constexpr SoundVoice kMineTick[] = {
    noise(5, 0.5f, Color::white, FilterType::highpass, 2400, 0, 0, 120, 0, 0, 0),
    tone(Wave::sine, 1480, 0, 45, 0.3f, 0, 120, 0, 0, 0, 0, 0),
    noise(5, 0.4f, Color::white, FilterType::highpass, 1900, 0, 0, 620, 0, 0, 0),
    tone(Wave::sine, 1110, 0, 45, 0.28f, 0, 620, 0, 0, 0, 0, 0),
};

// The charge: its key wound, set down, run down.
inline constexpr SoundVoice kChargeWind[] = {
    noise(16, 0.34f, Color::white, FilterType::bandpass, 2500, 1700, 1.4f, 0, 0, 0, 0),
    tone(Wave::sine, 690, 0, 40, 0.16f, 0, 0, 0, 0, 0, 0, 0),
    noise(16, 0.35f, Color::white, FilterType::bandpass, 2700, 1800, 1.4f, 95, 0, 0, 0),
    tone(Wave::sine, 740, 0, 40, 0.16f, 0, 95, 0, 0, 0, 0, 0),
    noise(16, 0.36f, Color::white, FilterType::bandpass, 2900, 1900, 1.4f, 185, 0, 0, 0),
    tone(Wave::sine, 790, 0, 40, 0.17f, 0, 185, 0, 0, 0, 0, 0),
    noise(8, 0.36f, Color::white, FilterType::highpass, 2000, 0, 0, 300, 0, 0, 0),
    tone(Wave::sine, 460, 0, 130, 0.22f, 0, 300, 0, 0, 0.1f, 0, 0),
};
inline constexpr SoundVoice kChargeDown[] = {
    noise(60, 0.45f, Color::brown, FilterType::lowpass, 900, 240, 0, 0, 0, 0, 0),
    tone(Wave::sine, 156, 72, 130, 0.5f, 0.4f, 0, 0, 0, 0, 0, 0),
    tone(Wave::sine, 540, 0, 150, 0.12f, 0, 0, 0, 0, 0.1f, 0, 0),
    noise(20, 0.18f, Color::white, FilterType::bandpass, 2200, 1500, 1.4f, 120, 0, 0, 0),
};
inline constexpr SoundVoice kChargeRun[] = {
    tone(Wave::triangle, 98, 0, 1000, 0.2f, 0.3f, 0, 5, 990, 0, 700, 0),
    tone(Wave::saw, 147, 0, 1000, 0.07f, 0, 0, 5, 990, 0, 900, 0),
    noise(12, 0.24f, Color::white, FilterType::bandpass, 2600, 0, 2, 120, 0, 0, 0),
    noise(12, 0.2f, Color::white, FilterType::bandpass, 2200, 0, 2, 370, 0, 0, 0),
    noise(12, 0.24f, Color::white, FilterType::bandpass, 2600, 0, 2, 620, 0, 0, 0),
    noise(12, 0.2f, Color::white, FilterType::bandpass, 2200, 0, 2, 870, 0, 0, 0),
};
// It has somebody: the drum hauls in.
inline constexpr SoundVoice kChargeHaul[] = {
    tone(Wave::saw, 66, 210, 640, 0.24f, 0.4f, 0, 80, 260, 0.1f, 1000, 0),
    noise(640, 0.34f, Color::pink, FilterType::bandpass, 380, 1900, 1.4f, 0, 420, 40, 0.1f),
    noise(60, 0.4f, Color::brown, FilterType::lowpass, 800, 220, 0, 640, 0, 0, 0),
    tone(Wave::sine, 140, 60, 120, 0.45f, 0.4f, 640, 0, 0, 0, 0, 0),
};

// The second sledge blow: what a doubled shot adds, too short to tire of.
inline constexpr SoundVoice kDoubleTaken[] = {
    rise(330, 0.5f, 0),
    tone(Wave::sine, 392, 0, 520, 0.24f, 0, 260, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1080, 0, 300, 0.1f, 0, 260, 0, 0, 0.2f, 0, 0),
    noise(7, 0.4f, Color::white, FilterType::highpass, 1800, 0, 0, 260, 0, 0, 0),
    tone(Wave::sine, 523, 0, 560, 0.24f, 0, 430, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1442, 0, 320, 0.1f, 0, 430, 0, 0, 0.2f, 0, 0),
    noise(7, 0.4f, Color::white, FilterType::highpass, 1800, 0, 0, 430, 0, 0, 0),
};
inline constexpr SoundVoice kDoubleEnding[] = {
    tone(Wave::sine, 523, 0, 300, 0.22f, 0, 0, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 392, 0, 420, 0.22f, 0, 170, 0, 0, 0.2f, 0, 0),
    fall(480, 0.45f, 120),
};
inline constexpr SoundVoice kDoubleBlow[] = {
    tone(Wave::sine, 392, 0, 140, 0.26f, 0, 0, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 523, 0, 200, 0.26f, 0, 55, 0, 0, 0.1f, 0, 0),
    noise(70, 0.4f, Color::pink, FilterType::bandpass, 900, 400, 1, 0, 0, 0, 0),
};

// The keg: its fuse spits, and a drum under it that nobody waits to hear the end of.
inline constexpr SoundVoice kKegFuse[] = {
    noise(820, 0.36f, Color::white, FilterType::bandpass, 4200, 5600, 1.2f, 0, 30, 640, 0),
    noise(820, 0.18f, Color::pink, FilterType::bandpass, 900, 1500, 1.2f, 0, 30, 640, 0),
    tone(Wave::sine, 92, 60, 240, 0.5f, 0.4f, 0, 0, 0, 0.1f, 0, 0),
    tone(Wave::sine, 92, 60, 240, 0.55f, 0.4f, 400, 0, 0, 0.1f, 0, 0),
};
inline constexpr SoundVoice kKegTaken[] = {
    tone(Wave::sine, 128, 74, 260, 0.5f, 0.3f, 0, 0, 0, 0.1f, 0, 0),
    noise(90, 0.4f, Color::brown, FilterType::bandpass, 460, 260, 1.2f, 0, 0, 0, 0),
    noise(8, 0.36f, Color::white, FilterType::highpass, 2200, 0, 0, 230, 0, 0, 0),
    noise(620, 0.36f, Color::white, FilterType::bandpass, 3900, 5400, 1.2f, 240, 60, 240, 0),
    rise(380, 0.4f, 260),
};

// The thorns: a hoop of briar drawn tight; and what struck it, pricked.
inline constexpr SoundVoice kThornsTaken[] = {
    noise(260, 0.42f, Color::pink, FilterType::bandpass, 620, 1500, 1.8f, 0, 120, 40, 0),
    noise(12, 0.3f, Color::white, FilterType::bandpass, 2900, 2000, 2, 90, 0, 0, 0),
    noise(12, 0.3f, Color::white, FilterType::bandpass, 3300, 2200, 2, 170, 0, 0, 0),
    noise(12, 0.32f, Color::white, FilterType::bandpass, 3700, 2500, 2, 236, 0, 0, 0),
    rise(340, 0.5f, 250),
    tone(Wave::triangle, 233, 311, 620, 0.16f, 0, 270, 120, 80, 0.2f, 1700, -6),
    tone(Wave::triangle, 349, 466, 620, 0.12f, 0, 270, 120, 80, 0.2f, 1900, 6),
};
inline constexpr SoundVoice kThornsBlow[] = {
    noise(10, 0.45f, Color::white, FilterType::highpass, 2700, 0, 0, 0, 0, 0, 0),
    noise(120, 0.36f, Color::white, FilterType::bandpass, 3600, 1500, 2, 0, 0, 0, 0),
    tone(Wave::saw, 720, 260, 150, 0.14f, 0.2f, 4, 0, 0, 0.1f, 2600, 0),
    tone(Wave::sine, 233, 155, 180, 0.24f, 0, 4, 0, 0, 0.1f, 0, 0),
};

// The night lantern: a shutter slid back, and a small clear light.
inline constexpr SoundVoice kSightTaken[] = {
    noise(150, 0.34f, Color::white, FilterType::bandpass, 1500, 2600, 1.8f, 0, 50, 30, 0),
    noise(6, 0.34f, Color::white, FilterType::highpass, 2300, 0, 0, 170, 0, 0, 0),
    tone(Wave::sine, 880, 0, 620, 0.14f, 0, 190, 60, 0, 0.3f, 0, 0),
    tone(Wave::sine, 1318, 0, 520, 0.09f, 0, 250, 60, 0, 0.3f, 0, 0),
    rise(260, 0.26f, 180),
};

// The horn, blown once: it has brass, breath and a room round it.
inline constexpr SoundVoice kHornCall[] = {
    tone(Wave::saw, 138, 147, 1050, 0.24f, 0.4f, 0, 90, 560, 0.35f, 1300, -5),
    tone(Wave::saw, 147, 0, 1050, 0.22f, 0.4f, 0, 110, 540, 0.35f, 1100, 5),
    tone(Wave::saw, 220, 0, 700, 0.14f, 0.3f, 330, 70, 300, 0.35f, 1700, 0),
    noise(1000, 0.08f, Color::pink, FilterType::bandpass, 900, 0, 1.2f, 0, 60, 640, 0.2f),
};
// The helpers' own voices while they are about, each a loop: the horn's hums, the hawk's bells
// swing, the hive never stops.
inline constexpr SoundVoice kHornIdle[] = {
    tone(Wave::saw, 73.5f, 0, 1400, 0.2f, 0.3f, 0, 5, 1390, 0, 480, 0),
    tone(Wave::saw, 74.6f, 0, 1400, 0.18f, 0.3f, 0, 5, 1390, 0, 480, 0),
    noise(1400, 0.08f, Color::pink, FilterType::bandpass, 620, 0, 1.2f, 0, 5, 1390, 0),
};
inline constexpr SoundVoice kHawkIdle[] = {
    noise(1400, 0.14f, Color::pink, FilterType::bandpass, 520, 0, 0.9f, 0, 5, 1390, 0),
    tone(Wave::sine, 2090, 0, 260, 0.1f, 0, 160, 0, 0, 0, 0, 0),
    tone(Wave::sine, 5420, 0, 120, 0.05f, 0, 160, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2350, 0, 260, 0.09f, 0, 820, 0, 0, 0, 0, 0),
    tone(Wave::sine, 6100, 0, 120, 0.045f, 0, 820, 0, 0, 0, 0, 0),
};
inline constexpr SoundVoice kHawkHunts[] = {
    noise(150, 0.4f, Color::pink, FilterType::bandpass, 420, 900, 1.2f, 0, 60, 10, 0),
    noise(150, 0.4f, Color::pink, FilterType::bandpass, 420, 900, 1.2f, 200, 60, 10, 0),
    noise(150, 0.4f, Color::pink, FilterType::bandpass, 420, 900, 1.2f, 400, 60, 10, 0),
    noise(150, 0.4f, Color::pink, FilterType::bandpass, 420, 900, 1.2f, 600, 60, 10, 0),
    tone(Wave::sine, 2090, 0, 150, 0.12f, 0, 110, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2350, 0, 150, 0.12f, 0, 310, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2090, 0, 150, 0.12f, 0, 510, 0, 0, 0, 0, 0),
    tone(Wave::sine, 2350, 0, 140, 0.12f, 0, 660, 0, 0, 0, 0, 0),
};
inline constexpr SoundVoice kHiveIdle[] = {
    tone(Wave::saw, 196, 0, 1400, 0.1f, 0.2f, 0, 5, 1390, 0, 1500, -14),
    tone(Wave::saw, 196, 0, 1400, 0.1f, 0.2f, 0, 5, 1390, 0, 1500, 11),
    tone(Wave::saw, 233, 0, 1400, 0.07f, 0.2f, 0, 5, 1390, 0, 1700, 4),
    noise(1400, 0.07f, Color::white, FilterType::bandpass, 3100, 0, 1.6f, 0, 5, 1390, 0),
};

// The traits: buckled on. The scout's is a strap and a quick step, the guard's a plate, the feed's
// a belt that runs on by itself.
inline constexpr SoundVoice kScoutTaken[] = {
    noise(120, 0.4f, Color::pink, FilterType::bandpass, 700, 1500, 1.6f, 0, 60, 10, 0),
    tone(Wave::sine, 160, 90, 70, 0.4f, 0.3f, 190, 0, 0, 0, 0, 0),
    tone(Wave::sine, 180, 100, 70, 0.4f, 0.3f, 320, 0, 0, 0, 0, 0),
    tone(Wave::sine, 200, 110, 70, 0.42f, 0.3f, 425, 0, 0, 0, 0, 0),
    noise(420, 0.36f, Color::pink, FilterType::bandpass, 600, 3000, 1, 420, 130, 0, 0.2f),
};
inline constexpr SoundVoice kTraitGuardTaken[] = {
    tone(Wave::sine, 165, 0, 700, 0.3f, 0, 0, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 455, 0, 420, 0.16f, 0, 0, 0, 0, 0.2f, 0, 0),
    noise(80, 0.5f, Color::pink, FilterType::bandpass, 700, 300, 0.9f, 0, 0, 0, 0.1f),
    tone(Wave::sine, 220, 0, 760, 0.3f, 0, 360, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 607, 0, 440, 0.16f, 0, 360, 0, 0, 0.2f, 0, 0),
    noise(80, 0.5f, Color::pink, FilterType::bandpass, 800, 340, 0.9f, 360, 0, 0, 0.1f),
};
inline constexpr SoundVoice kFeedTaken[] = {
    noise(14, 0.36f, Color::white, FilterType::bandpass, 2300, 1500, 1.6f, 0, 0, 0, 0),
    noise(14, 0.36f, Color::white, FilterType::bandpass, 2400, 1600, 1.6f, 90, 0, 0, 0),
    noise(14, 0.36f, Color::white, FilterType::bandpass, 2500, 1700, 1.6f, 170, 0, 0, 0),
    noise(14, 0.36f, Color::white, FilterType::bandpass, 2600, 1800, 1.6f, 240, 0, 0, 0),
    noise(14, 0.36f, Color::white, FilterType::bandpass, 2700, 1900, 1.6f, 300, 0, 0, 0),
    noise(14, 0.36f, Color::white, FilterType::bandpass, 2800, 2000, 1.6f, 354, 0, 0, 0),
    tone(Wave::sine, 540, 0, 420, 0.24f, 0, 430, 0, 0, 0.2f, 0, 0),
    tone(Wave::sine, 1490, 0, 260, 0.12f, 0, 430, 0, 0, 0.2f, 0, 0),
};

// The balloon's burner, tried once, for the games that tell taking it from flying with it.
inline constexpr SoundVoice kFlightTaken[] = {
    noise(6, 0.35f, Color::white, FilterType::highpass, 2300, 0, 0, 0, 0, 0, 0),
    rise(260, 0.4f, 20),
    noise(620, 0.6f, Color::brown, FilterType::lowpass, 500, 1200, 0, 120, 160, 160, 0.1f),
    tone(Wave::triangle, 98, 147, 620, 0.2f, 0, 160, 160, 160, 0.1f, 800, 0),
};

}  // namespace ge::classic::own_voices
