// The reader of FM instrument banks (fm_bank.hpp).
//
// ge:summary The FM bank reader: 36-byte records of two voices, their chip settings unpacked
// ge:keywords fm bank genmidi op2 record operator register unpack
// ge:skill audio
// ge:test tests/audio_fm_test.cpp
#include "audio/fm_bank.hpp"

#include <algorithm>
#include <cstring>

namespace ge::audio {

namespace {

constexpr std::string_view kMark = "#OPL_II#";
constexpr size_t kRecord = 36, kName = 32;

// Six bytes as the chip's registers for one operator have them.
FmOperator read_operator(const uint8_t* b) {
  FmOperator o;
  o.multiple = b[0] & 15;
  o.key_rate = (b[0] & 0x10) != 0;
  o.sustained = (b[0] & 0x20) != 0;
  o.vibrato = (b[0] & 0x40) != 0;
  o.tremolo = (b[0] & 0x80) != 0;
  o.attack = b[1] >> 4;
  o.decay = b[1] & 15;
  o.sustain = b[2] >> 4;
  o.release = b[2] & 15;
  o.wave = b[3] & 3;
  o.key_level = b[4] >> 6;
  o.level = b[5] & 63;
  return o;
}

}  // namespace

bool read_fm_bank(std::span<const uint8_t> bytes, std::string_view where, FmBank* out,
                  std::string* error) {
  const size_t need = kMark.size() + size_t{kFmInstruments} * kRecord;
  const bool marked =
      bytes.size() >= kMark.size() && std::memcmp(bytes.data(), kMark.data(), kMark.size()) == 0;
  if (!marked || bytes.size() < need) {
    if (error)
      *error = std::string(where) + ": " +
               (marked ? "the instrument bank is " + std::to_string(bytes.size()) +
                             " bytes long and its instruments take " + std::to_string(need)
                       : std::string("it is no bank of FM instruments (one begins #OPL_II#)")) +
               "; next: take the game's files again, or name its instrument bank";
    return false;
  }
  for (size_t k = 0; k < size_t{kFmInstruments}; k++) {
    const uint8_t* r = bytes.data() + kMark.size() + k * kRecord;
    FmInstrument& to = out->instruments[k];
    to.fixed = (r[0] & 1) != 0;
    to.doubled = (r[0] & 4) != 0;
    to.detune = (r[2] >> 1) - 64;
    to.note = r[3] & 127;
    for (size_t v = 0; v < 2; v++) {
      const uint8_t* p = r + 4 + v * 16;
      FmVoice& voice = to.voices[v];
      voice.modulator = read_operator(p);
      voice.feedback = p[6] >> 1 & 7;
      voice.additive = (p[6] & 1) != 0;
      voice.carrier = read_operator(p + 7);
      to.offset[v] = static_cast<int16_t>(uint16_t(p[14] | p[15] << 8));
    }
    to.name.clear();
    if (bytes.size() < need + (k + 1) * kName) continue;
    const auto* name = reinterpret_cast<const char*>(bytes.data() + need + k * kName);
    to.name.assign(name, std::find(name, name + kName, '\0'));
  }
  return true;
}

}  // namespace ge::audio
