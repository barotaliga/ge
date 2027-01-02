// THE FM CHIP: the two-operator frequency modulation synthesizer of the sound cards of the early
// nineties, as a module that makes sound. A voice is two sine-like operators, each with its own
// envelope: the first bends the second's phase (FM) or both are heard (additive). A game's or a
// player's instruments (fm_bank.hpp) are settings of those two; a song played on them is
// fm_song.hpp.
//
//   FmChip chip;
//   chip.patch(0, voice);           // what voice 0 sounds like
//   chip.pitch(0, 440.0);           // and how high
//   chip.level(0, 6);               // heard 6 steps of 0.75 dB below the loudest
//   chip.key(0, true);              // struck; `false` lets it go
//   chip.render(out, frames);       // stereo, at `kFmRate`
//
// It runs at the chip's own rate and in the chip's own whole numbers: a 1024-step wave as a table
// of logarithms, attenuations added, 13-bit samples summed. So the grain of it is right and the
// same calls give the same bits everywhere. The rates, levels and depths are those of the maker's
// application manual; how an attack curves between the manual's times is our own fit to them.
//
// ge:summary The FM chip: 18 voices of two operators, its waves, envelopes, scaling, vibrato
// ge:keywords fm synthesis opl opl2 opl3 adlib sound-blaster operator envelope adsr modulation
// ge:keywords feedback waveform key-scale tremolo vibrato chip log-sine ym3812 ymf262
// ge:skill audio
// ge:test tests/audio_fm_test.cpp
#pragma once

#include <array>
#include <cstdint>

namespace ge::audio {

inline constexpr int kFmRate = 49716;  // the chip's: its clock of 14.318 MHz over 288
inline constexpr int kFmVoices = 18;
inline constexpr int kFmLeastLevel = 63;  // the quietest level, 47.25 dB down

// One operator, in the chip's own numbers.
struct FmOperator {
  uint8_t multiple = 1;  // 0..15: the pitch times this (0: half)
  uint8_t attack = 15, decay = 0, sustain = 0, release = 15;  // 0..15, a higher rate is faster
  uint8_t level = 0;                                          // 0..63, 0.75 dB quieter each
  uint8_t key_level = 0;   // quieter as it goes higher: 0 no, 1 3 dB, 2 1.5 dB, 3 6 dB an octave
  uint8_t wave = 0;        // 0 sine, 1 its upper half, 2 both halves up, 3 rising quarters
  bool sustained = false;  // holds at the sustain level until it is let go
  bool tremolo = false, vibrato = false;
  bool key_rate = false;  // faster as it goes higher

  friend bool operator==(const FmOperator&, const FmOperator&) = default;
};

struct FmVoice {
  FmOperator modulator, carrier;
  uint8_t feedback = 0;   // 0..7: the modulator bent by itself
  bool additive = false;  // both are heard, neither bends the other

  friend bool operator==(const FmVoice&, const FmVoice&) = default;
};

class FmChip {
 public:
  FmChip() { clear(); }

  // Everything silent and every setting as at the start.
  void clear();
  // What voice `v` sounds like. Its level steps and its key stay as they are.
  void patch(int v, const FmVoice& voice);
  // How high, in Hz: to the chip's 10-bit number in the lowest of its eight octaves that holds it.
  void pitch(int v, double hz);
  // The same in the chip's own terms: a number of 0..1023 and an octave of 0..7.
  void pitch(int v, int number, int octave);
  // How far below the loudest it is heard, in steps of 0.75 dB, in place of the level its patch
  // gives the carrier. Of two operators heard side by side the first keeps its own when that is
  // quieter.
  void level(int v, int steps);
  // Which sides it is heard on.
  void sides(int v, bool left, bool right);
  // The wheel's vibrato, over the patch's own.
  void wobble(int v, bool on);
  void key(int v, bool down);
  // Silent at once.
  void cut(int v);

  // What voice `v` is set to now: what a card's registers would hold.
  struct Setting {
    int number = 0, octave = 0;
    int first = 0, second = 0;  // the two operators' levels, 0..63
    bool struck = false;
    friend bool operator==(const Setting&, const Setting&) = default;
  };
  Setting setting(int v) const;
  // Whether it is struck or still dying away, and how far down its envelope is (0 the loudest, 511
  // silent, 0.1875 dB each).
  bool sounding(int v) const;
  int envelope(int v) const;

  // `frames` of interleaved stereo at `kFmRate`; 1 is the loudest the card's 16 bits hold.
  void render(float* out, int frames);

 private:
  enum class Phase : uint8_t { off, attack, decay, sustain, release };
  struct Operator {
    FmOperator set;
    Phase phase = Phase::off;
    uint32_t turn = 0;               // where in the wave, 19 bits
    uint32_t step = 0;               // a sample's part of it
    int64_t down = 0;                // the envelope: 32.32 steps of 0.1875 dB below the loudest
    int attenuation = 0;             // the level and the key's part, in the same steps
    int64_t decay = 0, release = 0;  // a sample's steps down, 32.32
    uint32_t attack = 0;             // a sample's part of the way up, 0.32
  };
  struct Voice {
    Operator modulator, carrier;
    uint8_t feedback = 0;
    bool additive = false, left = true, right = true, wobble = false, struck = false;
    int number = 0, octave = 0, level = -1;  // -1: the patch's own
    std::array<int, 2> last{};               // the modulator's two before this one
  };

  void settle(Voice& v);
  static void settle(Operator& o, const Voice& v, int level);
  static int first_level(const Voice& v);
  static int second_level(const Voice& v);
  static void advance(Operator& o);
  int sample(Operator& o, const Voice& v, int bend) const;

  std::array<Voice, kFmVoices> voices_;
  uint32_t tremolo_at_ = 0, vibrato_at_ = 0;
  int tremolo_ = 0;           // now, in steps of the wave's logarithm
  uint32_t vibrato_ = 65536;  // now, the pitch times this, 16.16
};

}  // namespace ge::audio
