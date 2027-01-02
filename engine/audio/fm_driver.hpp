// THE RULES OF AN FM DRIVER: what a game's sound library did between a song's notes and the chip,
// as a table of functions. Games of the time shared the chip and the song formats, not these: how
// loud a note comes out, which number a pitch gets and which note drops out when the voices run
// out. So a game hands in its instruments (`FmBank`) and its rules (`FmCard::driver`), and the song
// reader, the chip and the player know neither.
//
// Another library is another `FmDriver` beside this one, its rules measured on a recording of its
// commands to the chip and held by a golden like `tests/golden/audio_fm_card.txt`.
//
// `fm_bank_driver` is the library whose banks begin "#OPL_II#" (fm_bank.hpp), and the default:
//   LOUDNESS. The strength and the channel's volume each go through one curve, and their product is
//   the carrier's level; the instrument's own level for it is not used.
//   WHICH NOTE GIVES WAY. The newest on the highest channel in use, the drums' being the highest,
//   so the tune on the low channels holds. Where doubled instruments sound, all that is older than
//   the newest second voice is safe.
//
// ge:summary What a game's FM sound library did with notes: loudness, pitch, which note gives way
// ge:keywords fm driver rules sound-library loudness pitch voice-stealing priority FmDriver
// ge:skill audio
// ge:test tests/audio_fm_song_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "audio/fm.hpp"

namespace ge::audio {

inline constexpr int kFmNoteParts = 32;  // the parts of a half step a pitch counts in

struct FmPitch {  // as the chip takes it (`FmChip::pitch`)
  int number = 0, octave = 0;
};
struct FmSounding {  // a voice in use
  uint8_t channel = 0;
  bool second = false;  // of a doubled instrument
};

struct FmDriver {
  // The carrier's level, 0..63: its instrument's own, the note's strength and the channel's volume,
  // both 0..127.
  int (*level)(int own, int strength, int volume);
  // The pitch of a place counted in 32nds of a half step, the card's note 0 at 64.
  FmPitch (*pitch)(int place);
  // Which of the sounding voices makes room, given the oldest first.
  size_t (*gives_way)(std::span<const FmSounding> notes);
};

const FmDriver& fm_bank_driver();

}  // namespace ge::audio
