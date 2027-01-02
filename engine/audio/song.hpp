// A SONG AS NOTES: what an instrument is asked to play and when, read from a file that holds no
// sound. Two formats, told apart by content, become one list of events, so an instrument (the FM
// card, fm_song.hpp) never knows which it plays:
//   MIDI  standard MIDI files: types 0 and 1, every track merged, the tempo map followed
//   MUS   the short form of it: one track, 140 steps a second, each channel's loudness remembered
// Another format is another reader here that fills the same `Song`.
//
// THE EVENTS carry MIDI's own numbers whichever format they came from: channels 0 to 15 with the
// drums on `kDrumChannel`, a bend of 0..16383 about 8192, a controller by its MIDI number. Times
// are nanoseconds from the start.
//
// LOOPS. A MIDI file may mark where it goes round with the marker texts `loopStart` and
// `loopEnd`; without them the whole song does.
//
// A file from a stranger is read with care: every length is checked, a file cut short or with an
// event that cannot be is refused with its name, the place and what to do.
//
// ge:summary Songs as notes: MIDI and MUS files told by content into one list of timed events
// ge:keywords song midi mid mus music notes events tempo controller program sequencer smf
// ge:keywords loop-markers read_song song_format short-form
// ge:skill audio
// ge:test tests/audio_song_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::audio {

enum class SongFormat : uint8_t { none, midi, mus };

// What the bytes are, by how they begin.
SongFormat song_format(std::span<const uint8_t> bytes);

inline constexpr int kSongChannels = 16;
inline constexpr int kDrumChannel = 9;

// The controllers an instrument here answers to, by their MIDI numbers.
namespace controller {
inline constexpr int kModulation = 1, kDataEntry = 6, kVolume = 7, kPan = 10, kExpression = 11,
                     kSustain = 64, kParameterLow = 100, kParameterHigh = 101, kSoundsOff = 120,
                     kReset = 121, kNotesOff = 123;
}

enum class SongEventKind : uint8_t { note_off, note_on, control, program, bend };

struct SongEvent {
  int64_t at_ns = 0;
  SongEventKind kind = SongEventKind::note_off;
  uint8_t channel = 0;
  uint8_t key = 0;     // the note, the controller or the program
  uint16_t value = 0;  // the loudness 1..127, the controller's value, or the bend 0..16383
};

struct Song {
  SongFormat format = SongFormat::none;
  std::vector<SongEvent> events;  // in order of time, and as the file has them within a moment
  int64_t length_ns = 0;
  int64_t loop_start_ns = 0;  // where it goes round: from `loop_end_ns` back to here
  int64_t loop_end_ns = 0;
};

// The song in `bytes`. False with a line naming `where` in `*error`.
bool read_song(std::span<const uint8_t> bytes, std::string_view where, Song* out,
               std::string* error);

}  // namespace ge::audio
