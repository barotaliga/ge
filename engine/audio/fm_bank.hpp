// A BANK OF FM INSTRUMENTS: for each of General MIDI's 128 programs and its drums 35 to 81, what
// an FM voice (fm.hpp) is set to. Read from the bank files games of the time carried among their
// own data ("#OPL_II#" at the start: 175 records of 36 bytes, then their names, 32 bytes each), so
// a song sounds through the instruments it was written with.
//
// An instrument is one voice, or two together a hair apart in pitch (`doubled`). A drum has its
// own pitch whatever note struck it (`fixed`). `offset` moves a melodic voice by half steps. Notes
// here are the card's: its 48 is middle C, where MIDI's is 60, so most instruments have an offset
// of -12.
//
// ge:summary A bank of FM instruments: 128 programs and 47 drums read from a game's bank file
// ge:keywords fm bank instruments genmidi op2 opl patch timbre general-midi drums percussion
// ge:keywords read_fm_bank fm-instrument
// ge:skill audio
// ge:test tests/audio_fm_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "audio/fm.hpp"

namespace ge::audio {

inline constexpr int kFmPrograms = 128;
inline constexpr int kFmFirstDrum = 35, kFmLastDrum = 81;
inline constexpr int kFmInstruments = kFmPrograms + kFmLastDrum - kFmFirstDrum + 1;

struct FmInstrument {
  std::array<FmVoice, 2> voices;
  std::array<int16_t, 2> offset{};  // half steps added to the note
  bool doubled = false;
  bool fixed = false;  // plays `note` whatever was struck
  uint8_t note = 48;
  int detune = 0;  // the second voice's, in 32nds of a half step
  std::string name;
};

struct FmBank {
  std::array<FmInstrument, kFmInstruments> instruments;

  // What `program` plays on a melodic channel; what drum `key` is, or null when it has none.
  const FmInstrument& program(int number) const {
    return instruments[static_cast<size_t>(number & 127)];
  }
  const FmInstrument* drum(int key) const {
    return key < kFmFirstDrum || key > kFmLastDrum
               ? nullptr
               : &instruments[static_cast<size_t>(kFmPrograms + key - kFmFirstDrum)];
  }
};

// The bank in `bytes`. False with a line naming `where` in `*error`. One without its names reads.
bool read_fm_bank(std::span<const uint8_t> bytes, std::string_view where, FmBank* out,
                  std::string* error);

}  // namespace ge::audio
