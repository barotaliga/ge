// The FM chip (fm.hpp).
//
// THE NUMBERS. Loudness is a logarithm throughout: 256 steps halve it (6.02 dB), and one step of
// the envelope (0.1875 dB) is 8 of them. A sample is the wave's logarithm plus the envelope's
// steps, turned back by one table of powers and a shift.
//
// THE ENVELOPE'S SPEED. A rate of 0 to 15 and the key's part of it make a number from 0 to 63.
// Each four double the speed and the remainder goes 4, 5, 6, 7 of a quarter. At number 4 a fall
// takes 4096 samples a step, and the whole climb 141312 (the manual's 2.83 s at 50 kHz). A climb
// closes a fixed part of what is left each sample, towards a point a little above the loudest,
// which gives the manual's times for both 0 to 100% and 10 to 90%.
//
// ge:summary The FM chip's tables, envelopes and samples in whole numbers
// ge:keywords fm chip opl log-sine exponent-table envelope-rate key-scale block f-number
// ge:skill audio determinism
// ge:test tests/audio_fm_test.cpp
#include "audio/fm.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::audio {

namespace {

namespace libm = core::libm;

constexpr double kPi = 3.14159265358979323846;
constexpr int kSilent = 511;                // the envelope's lowest step, 96 dB
constexpr int64_t kOne = int64_t{1} << 32;  // one step of it
constexpr int64_t kBottom = int64_t{kSilent} * kOne;
constexpr int64_t kFall = kOne / 4096;       // a sample's at the slowest rate
constexpr double kClimb = 1.0 / 33855;       // and its part of the way up
constexpr int kOver = 8;                     // the point a climb makes for
constexpr int kMute = 1 << 13;               // a logarithm past every sound
constexpr uint32_t kTremoloSamples = 13440;  // 3.7 Hz
constexpr int kTremoloDeep = 43;             // 1 dB
constexpr uint32_t kVibratoSamples = 8192;   // 6.07 Hz
constexpr double kVibratoCents = 7;
constexpr std::array<uint8_t, 16> kTwiceMultiple = {1,  2,  4,  6,  8,  10, 12, 14,
                                                    16, 18, 20, 20, 24, 24, 30, 30};
// 3 dB an octave in the highest one by the pitch number's top four bits, in the envelope's steps.
constexpr std::array<int, 16> kKeyLevel = {0,  48,  64,  74,  80,  86,  90,  94,
                                           96, 100, 102, 104, 106, 108, 110, 112};

struct Tables {
  std::array<uint16_t, 256> sine;   // a quarter wave's logarithm
  std::array<uint16_t, 256> power;  // 2^(1 - x/256) - 1, 10 bits
  std::array<uint32_t, 64> climb;   // the part closed a sample at each rate number
  std::array<uint32_t, 8> wobble;   // the vibrato's eight pitches
  Tables() {
    for (size_t k = 0; k < 256; k++) {
      const double s = libm::sin((static_cast<double>(k) + 0.5) * kPi / 512);
      sine[k] = static_cast<uint16_t>(std::lround(-libm::log2(s) * 256));
      const double p = libm::pow(2, static_cast<double>(255 - k) / 256);
      power[k] = static_cast<uint16_t>(std::lround((p - 1) * 1024));
    }
    for (size_t r = 0; r < 64; r++) {
      const double speed =
          static_cast<double>(4 + (r & 3)) / 4 * static_cast<double>(uint32_t{1} << (r >> 2)) / 2;
      const double part = -libm::expm1(-speed * kClimb);
      climb[r] = r < 4 ? 0 : r >= 60 ? UINT32_MAX : static_cast<uint32_t>(part * 4294967296.0);
    }
    constexpr std::array<double, 8> kSwing = {0, 0.5, 1, 0.5, 0, -0.5, -1, -0.5};
    for (size_t k = 0; k < 8; k++)
      wobble[k] = static_cast<uint32_t>(
          std::lround(libm::pow(2, kSwing[k] * kVibratoCents / 1200) * 65536));
  }
};

const Tables& tables() {
  static const Tables t;
  return t;
}

// The rate number: the setting's four and the key's part, 0 when the setting is 0.
int rate_of(int setting, int key) { return setting == 0 ? 0 : std::min(63, setting * 4 + key); }

int64_t fall_of(int rate) {
  if (rate < 4) return 0;
  if (rate >= 60) rate = 60;
  return (kFall * (4 + (rate & 3)) << (rate >> 2)) / 8;
}

// The wave at `turn` of 1024 as a logarithm; `*under` when it is below the line.
int wave_at(int wave, int turn, bool* under) {
  const Tables& t = tables();
  const bool second = (turn & 512) != 0, falling = (turn & 256) != 0;
  *under = wave == 0 && second;
  if ((wave == 1 && second) || (wave == 3 && falling)) return kMute;
  return t.sine[static_cast<size_t>(falling ? 255 - (turn & 255) : turn & 255)];
}

}  // namespace

void FmChip::clear() {
  voices_ = {};
  tremolo_at_ = vibrato_at_ = 0;
  tremolo_ = 0;
  vibrato_ = 65536;
  for (Voice& v : voices_) {
    v.modulator.down = v.carrier.down = kBottom;
    settle(v);
  }
}

void FmChip::settle(Voice& v) {
  settle(v.modulator, v, first_level(v));
  settle(v.carrier, v, second_level(v));
}

int FmChip::first_level(const Voice& v) {
  const int own = v.modulator.set.level;
  return v.additive ? std::max(own, v.level) : own;
}

int FmChip::second_level(const Voice& v) { return v.level < 0 ? v.carrier.set.level : v.level; }

FmChip::Setting FmChip::setting(int v) const {
  const Voice& of = voices_[static_cast<size_t>(v)];
  return {.number = of.number,
          .octave = of.octave,
          .first = first_level(of),
          .second = second_level(of),
          .struck = of.struck};
}

// What a voice's settings come to for one of its operators.
void FmChip::settle(Operator& o, const Voice& v, int level) {
  const uint32_t pitch = static_cast<uint32_t>(v.number) << v.octave;
  o.step = pitch * kTwiceMultiple[o.set.multiple & 15] >> 2;
  const int high = std::max(0, kKeyLevel[static_cast<size_t>(v.number >> 6)] - 16 * (7 - v.octave));
  constexpr std::array<int, 4> kHalves = {0, 2, 1, 4};
  o.attenuation = level * 4 + high * kHalves[o.set.key_level & 3] / 2;
  const int scale = v.octave * 2 + (v.number >> 8 & 1);
  const int key = o.set.key_rate ? scale : scale >> 2;
  o.attack = tables().climb[static_cast<size_t>(rate_of(o.set.attack, key))];
  o.decay = fall_of(rate_of(o.set.decay, key));
  o.release = fall_of(rate_of(o.set.release, key));
}

void FmChip::patch(int v, const FmVoice& voice) {
  Voice& to = voices_[static_cast<size_t>(v)];
  to.modulator.set = voice.modulator;
  to.carrier.set = voice.carrier;
  to.feedback = voice.feedback & 7;
  to.additive = voice.additive;
  settle(to);
}

void FmChip::pitch(int v, double hz) {
  double number = std::max(0.0, hz) * 1048576.0 / kFmRate;  // in the lowest octave
  int octave = 0;
  while (octave < 7 && number > 1023) number /= 2, octave++;
  pitch(v, static_cast<int>(std::min(1023.0, number + 0.5)), octave);
}

void FmChip::pitch(int v, int number, int octave) {
  Voice& to = voices_[static_cast<size_t>(v)];
  to.number = std::clamp(number, 0, 1023);
  to.octave = std::clamp(octave, 0, 7);
  settle(to);
}

void FmChip::level(int v, int steps) {
  Voice& to = voices_[static_cast<size_t>(v)];
  to.level = std::clamp(steps, 0, kFmLeastLevel);
  settle(to);
}

void FmChip::sides(int v, bool left, bool right) {
  voices_[static_cast<size_t>(v)].left = left;
  voices_[static_cast<size_t>(v)].right = right;
}

void FmChip::wobble(int v, bool on) { voices_[static_cast<size_t>(v)].wobble = on; }

void FmChip::key(int v, bool down) {
  Voice& to = voices_[static_cast<size_t>(v)];
  for (Operator* o : {&to.modulator, &to.carrier}) {
    if (down) {
      o->phase = Phase::attack;  // from where its envelope is, the wave from its start
      o->turn = 0;
    } else if (o->phase != Phase::off) {
      o->phase = Phase::release;
    }
  }
  to.struck = down;
  if (down) to.last = {};
}

void FmChip::cut(int v) {
  Voice& to = voices_[static_cast<size_t>(v)];
  for (Operator* o : {&to.modulator, &to.carrier}) o->phase = Phase::off, o->down = kBottom;
  to.struck = false;
  to.last = {};
}

int FmChip::envelope(int v) const {
  const Voice& of = voices_[static_cast<size_t>(v)];
  const auto at = [](const Operator& o) {
    return o.phase == Phase::off ? kSilent : static_cast<int>(o.down >> 32);
  };
  return of.additive ? std::min(at(of.modulator), at(of.carrier)) : at(of.carrier);
}

bool FmChip::sounding(int v) const {
  const Voice& of = voices_[static_cast<size_t>(v)];
  return of.carrier.phase != Phase::off || (of.additive && of.modulator.phase != Phase::off);
}

void FmChip::advance(Operator& o) {
  switch (o.phase) {
    case Phase::off:
      return;
    case Phase::attack: {
      const int64_t left = o.down + kOver * kOne;
      o.down -= o.attack == UINT32_MAX ? left : (left >> 16) * (o.attack >> 4) >> 12;
      if (o.down > 0) return;
      o.down = 0;
      o.phase = Phase::decay;
      return;
    }
    case Phase::decay: {
      const int64_t hold = (o.set.sustain == 15 ? 31 : o.set.sustain) * (16 * kOne);
      o.down += o.decay;
      if (o.down < hold) return;
      o.down = std::min(hold, kBottom);
      o.phase = Phase::sustain;
      return;
    }
    case Phase::sustain:
      if (o.set.sustained) return;
      [[fallthrough]];
    case Phase::release:
      o.down += o.release;
      if (o.down < kBottom) return;
      o.down = kBottom;
      o.phase = Phase::off;
      return;
  }
}

// One operator's next sample, -4084..4084, its phase bent by `bend` of 1024 a turn.
int FmChip::sample(Operator& o, const Voice& v, int bend) const {
  const int down = static_cast<int>(o.down >> 32) + o.attenuation;
  const int turn = static_cast<int>(o.turn >> 9) + bend;
  o.turn +=
      o.set.vibrato || v.wobble ? static_cast<uint32_t>(uint64_t{o.step} * vibrato_ >> 16) : o.step;
  const bool off = o.phase == Phase::off;
  advance(o);
  if (off || down >= kSilent) return 0;
  bool under = false;
  const int log =
      wave_at(o.set.wave & 3, turn & 1023, &under) + down * 8 + (o.set.tremolo ? tremolo_ : 0);
  if (log >= kMute) return 0;
  const int level = (tables().power[static_cast<size_t>(log & 255)] + 1024) * 2 >> (log >> 8);
  return under ? -level : level;
}

void FmChip::render(float* out, int frames) {
  for (int k = 0; k < frames; k++) {
    tremolo_at_ = tremolo_at_ + 1 == kTremoloSamples ? 0 : tremolo_at_ + 1;
    vibrato_at_ = (vibrato_at_ + 1) % kVibratoSamples;
    const int swing = static_cast<int>(std::min(tremolo_at_, kTremoloSamples - tremolo_at_) * 2 *
                                       kTremoloDeep / kTremoloSamples);
    tremolo_ = swing;
    vibrato_ = tables().wobble[vibrato_at_ * 8 / kVibratoSamples];
    int left = 0, right = 0;
    for (Voice& v : voices_) {
      if (v.modulator.phase == Phase::off && v.carrier.phase == Phase::off) continue;
      const int self = v.feedback ? (v.last[0] + v.last[1]) >> (9 - v.feedback) : 0;
      const int first = sample(v.modulator, v, self);
      v.last = {v.last[1], first};
      const int heard = v.additive ? first + sample(v.carrier, v, 0) : sample(v.carrier, v, first);
      if (v.left) left += heard;
      if (v.right) right += heard;
    }
    constexpr float kScale = 1.0f / 32768;
    out[size_t(k) * 2] = static_cast<float>(std::clamp(left, -32768, 32767)) * kScale;
    out[size_t(k) * 2 + 1] = static_cast<float>(std::clamp(right, -32768, 32767)) * kScale;
  }
}

}  // namespace ge::audio
