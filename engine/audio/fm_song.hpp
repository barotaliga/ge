// A SONG ON THE FM CARD: the notes of a song (song.hpp) played by an FM chip (fm.hpp) with a bank
// of instruments (fm_bank.hpp), as a sound stream. So a song is played by what plays any long
// sound: `MusicPlayer::instruments` takes a bank, and a song then goes through the same player as
// a FLAC, its thread, its fades and its fader included.
//
// THE CARD. `FmCard` says which: the common one has 9 voices and one channel of sound; the later
// one 18 voices, each on the left, the right or both.
//
// THE RULES are those of the sound library a song was written for (`FmCard::driver`,
// fm_driver.hpp), measured on it: the song comes out as its players heard it, down to which note
// drops out.
//
// VOICES. A note takes the voice that has been silent or let go the longest, so a tail rings as
// long as it can. With none left the driver says which note gives way. A second voice never takes
// one that is in use.
//
// LOUDNESS is the driver's too. A player's music setting was no fader then but a lid on the
// channels' volumes: `FmCard::ceiling`.
//
// WHAT A CHANNEL OBEYS. Volume, pan, bend and the program. A song in MIDI also has its expression,
// its wheel (vibrato on or off), its pedal and how far it bends; the driver knew none of them, and
// a song in the short form that sets them is played as it was heard, without.
//
// GOING ROUND. Sought back to its loop's start from its loop's end, the notes still sounding are
// let go and ring out under the beginning: nothing is cut and nothing is heard between. Sought
// anywhere else it starts silent there, with every channel set as it would be.
//
// ge:summary A song played on the FM chip as a sound stream: voices shared out, loudness, loops
// ge:keywords fm song midi mus stream voice-allocation steal polyphony loudness pan sustain bend
// ge:keywords open_fm_song fm-card seamless loop
// ge:skill audio
// ge:test tests/audio_fm_song_test.cpp
#pragma once

#include <memory>

#include "audio/fm_bank.hpp"
#include "audio/fm_driver.hpp"
#include "audio/song.hpp"
#include "audio/sound_file.hpp"

namespace ge::audio {

struct FmCard {
  int voices = 9;       // 1..kFmVoices
  bool stereo = false;  // a channel's pan puts it on one side or on both
  const FmDriver* driver = &fm_bank_driver();
  int ceiling = 127;  // no channel's volume goes above it, 0..127
  float gain = 2;     // a song's peaks beside a mastered recording's
};

// `song` as sound: stereo at `kFmRate`, its loop in `info()`. It ends `kFmTailS` after its last
// event, so what rings is heard out.
inline constexpr int kFmTailS = 2;
class FmSong : public SoundStream {
 public:
  // What the card's voice `v` is set to where the song has come.
  virtual FmChip::Setting setting(int v) const = 0;
};
std::unique_ptr<FmSong> open_fm_song(Song song, std::shared_ptr<const FmBank> bank,
                                     const FmCard& card = {});

}  // namespace ge::audio
