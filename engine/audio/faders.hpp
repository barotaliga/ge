// THE FADERS ANY GAME CAN USE: three buses by what a sound is, each a fader the player sets.
//
//   kBusEffects   every sound the world makes at a moment: weapons, pickups, pain, doors, menus
//   kBusMusic     the soundtrack (MusicPlayer's bus): CD tracks, a level's music
//   kBusAmbience  what a place sounds like while you stand in it: a level's ambient loops (water,
//                 wind, the hum of a machine), an entity's looping sound
//   kBusVoices    the fourth: free for the game (talkers off the network, a movie's sound)
//
// THE MASTER (`volume`) is the game's whole sound but the music: it scales the effects and the
// ambience, as the classic games' `volume` scales every sound but the CD's, and the music has its
// own (`bgmvolume`, `s_volume_music` the same setting). Each of the three faders sits under that
// and multiplies it: `s_volume_effects`, `s_volume_ambience` (window_cvars.hpp binds them beside
// `volume`) and the music's. `heard` false (`s_enable 0`, or the window away while `s_autofocus`
// says to be quiet) silences all three. `mix_of` is the one place they are folded together.
//
// ge:summary The faders any game can use: effects, music and ambience buses under the master
// ge:keywords faders bus effects music ambience ambient-bus mix_of apply_faders volume
// ge:keywords s_volume_effects s_volume_music s_volume_ambience bgmvolume master bus-convention
// ge:skill audio
// ge:test tests/audio_faders_test.cpp
#pragma once

#include "audio/synth.hpp"

namespace ge::audio {

inline constexpr int kBusEffects = 0;
inline constexpr int kBusMusic = 1;  // MusicPlayer's own bus
inline constexpr int kBusAmbience = 2;
inline constexpr int kBusVoices = 3;
static_assert(kBusVoices < kBuses, "the faders' buses must fit the synth's");

struct Faders {
  double master = 1;  // `volume`: the effects and the ambience, not the music
  double effects = 1, music = 1, ambience = 1;
  bool heard = true;  // false: nothing at all
};

struct BusGains {
  float effects, music, ambience;
};

// The faders folded into the buses' gains: each held to 0..1, the master over the effects and the
// ambience, `heard` over all three.
BusGains mix_of(const Faders& f);
// Hand them to the synth; a fader moved is heard over `glide_s` (0: at once).
void apply_faders(Synth& synth, const Faders& f, float glide_s = 0.05f);

}  // namespace ge::audio
