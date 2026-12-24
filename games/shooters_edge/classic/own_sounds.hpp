// OUR OWN WEAPONS' AND ITEMS' SOUNDS (`cr_items se`): a shot, a spin, a blast, a bounce, a case of
// nails or a flask of health taken up, each written for the thing of ours it belongs to and played
// on the engine's synth (audio/synth.hpp), so nothing of the game's own is heard under ours. No
// recording is kept in the tree and none is read: a sound is a few voices (tones, noises and their
// filters) rendered once into samples, the same on every machine.
//
// - WHICH (`own_sound_of`): a row a sound file of a game's, by its name under `sound/`; empty for
//   what is none of ours, which stays the game's (a voice, a door, a power).
// - HOW THEY ARE MADE: iron, wood, brass and powder, as the models are. A shot is a crack (white
//   noise, its top falling fast), a body (a low tone falling, driven), the metal of the gun moving
//   after it (short high tones that share no scale) and the air it leaves behind (a darker noise,
//   longer). What a weapon shares with another it shares here: the pistol and the machine gun are
//   one family, the two nailguns another.
// - LOOPS (`OwnSound::loops`): a missile's flight, a hum, a spin: the end laid over the beginning,
//   so it goes round with no seam.
//
// ge:summary Our own weapons' and items' sounds, played on the synth in place of a game's own
// ge:keywords own-sounds weapon-sound cr_items-se synth shot blast loop ricochet own_sound
// ge:keywords own_sound_of health armour pickup-sound machgf rocklx railgf hyprbf r_exp3 lstart
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "audio/pcm.hpp"
#include "audio/sound.hpp"

namespace ge::classic {

// One of ours: what it is (`what`), its voices, and how it is rendered.
struct OwnSound {
  std::string_view name;  // "rocket_launch"
  std::string_view what;  // what it should feel like, for whoever tunes it
  std::span<const audio::SoundVoice> voices;
  float seconds = 0.5f;  // its length; a loop's, once round
  float level_db = -12;  // its loudest 10 ms, dB under full scale
  bool loops = false;
  float pitch = 1;  // the voices played this much higher (a variant of another's)
};
std::span<const OwnSound> own_sounds();
const OwnSound* find_own_sound(std::string_view name);

// A sound file of a game's (under `sound/`, as the game names it) and ours in its place.
struct OwnSoundRow {
  std::string_view file, sound;
  std::string_view game = {};  // the one game (its content row's id) it holds for; empty: any
};
std::span<const OwnSoundRow> own_sound_rows();
// The sound of ours heard for `file` (any case, with or without `sound/` before it) in `game` (its
// content row's id: two games may give one name to two things); null: none.
const OwnSound* own_sound_of(std::string_view file, std::string_view game = {});

// `s` as samples, rendered now; a loop's `loop_start` and `loop_end` are set.
audio::Pcm own_sound(const OwnSound& s);

}  // namespace ge::classic
