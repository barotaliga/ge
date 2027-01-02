// The rules of the FM drivers there are (fm_driver.hpp).
//
// ge:summary The bank driver's rules: its loudness curve, its pitch numbers, which note gives way
// ge:keywords fm driver loudness curve volume f-number octave pitch voice steal
// ge:skill audio determinism
// ge:test tests/audio_fm_song_test.cpp
#include "audio/fm_driver.hpp"

#include <algorithm>
#include <array>
#include <iterator>

#include "audio/song.hpp"
#include "core/libm/libm.hpp"

namespace ge::audio {

namespace {

// The loudness curve, measured on the driver note by note.
constexpr std::array<uint8_t, 128> kCurve = {
    0,   1,   3,   5,   6,   8,   10,  11,  13,  14,  16,  17,  19,  20,  22,  23,  25,  26,  27,
    29,  30,  32,  33,  34,  36,  37,  39,  41,  43,  45,  47,  49,  50,  52,  54,  55,  57,  59,
    60,  61,  63,  64,  66,  67,  68,  69,  71,  72,  73,  74,  75,  76,  77,  79,  80,  81,  82,
    83,  84,  84,  85,  86,  87,  88,  89,  90,  91,  92,  92,  93,  94,  95,  96,  96,  97,  98,
    99,  99,  100, 101, 101, 102, 103, 103, 104, 105, 105, 106, 107, 107, 108, 109, 109, 110, 110,
    111, 112, 112, 113, 113, 114, 114, 115, 115, 116, 117, 117, 118, 118, 119, 119, 120, 120, 121,
    121, 122, 122, 123, 123, 123, 124, 124, 125, 125, 126, 126, 127, 127,
};

// The instrument's own level is not used.
int level_of(int /*own*/, int strength, int volume) {
  return kFmLeastLevel -
         (kCurve[static_cast<size_t>(strength)] * (kCurve[static_cast<size_t>(volume)] + 1) >> 8);
}

// The chip's number and octave for a place on the scale of 32nds of a half step, where note 0 is
// at 64. From place 284 on an octave's numbers go round, 513 to 1022.
FmPitch pitch_at(int place) {
  constexpr int kOctave = 12 * kFmNoteParts;
  const int up = std::max(place, 0) - 284;
  const int octave = up < 0 ? 0 : std::min(7, up / kOctave);
  const double in = static_cast<double>(up - octave * kOctave) / kOctave;
  return {.number = std::min(1023, static_cast<int>(513.005 * core::libm::pow(2, in))),
          .octave = octave};
}

// How much sooner a channel's notes go than another's.
int expendable(const FmSounding& s) {
  return s.channel == kDrumChannel ? kSongChannels : int{s.channel};
}

size_t gives_way(std::span<const FmSounding> notes) {
  const auto newest_second =
      std::find_if(notes.rbegin(), notes.rend(), [](const FmSounding& s) { return s.second; });
  const auto safe = newest_second == notes.rend() ? notes.rend() : std::next(newest_second);
  // From the newest back, so of one channel's notes the newest is met first.
  const auto going = std::max_element(
      notes.rbegin(), safe,
      [](const FmSounding& a, const FmSounding& b) { return expendable(a) < expendable(b); });
  return static_cast<size_t>(std::distance(going, notes.rend())) - 1;
}

}  // namespace

const FmDriver& fm_bank_driver() {
  static constexpr FmDriver d{.level = level_of, .pitch = pitch_at, .gives_way = gives_way};
  return d;
}

}  // namespace ge::audio
