// A song's notes shared out over the FM chip's voices (fm_song.hpp).
//
// ge:summary The FM song stream: channels' state, notes to voices, pitch and loudness, seeking
// ge:keywords fm song sequencer channel voice steal pitch-bend parameter sustain-pedal
// ge:skill audio
// ge:test tests/audio_fm_song_test.cpp
#include "audio/fm_song.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace ge::audio {

namespace {

constexpr int kNoParameter = 0x3fff;
constexpr int kBendCentre = 8192;
constexpr int kNotes = 96;      // the card's: 0 to 95
constexpr int kLooseDrum = 60;  // what a drum without a pitch of its own plays
constexpr int kWheelOn = 64;    // the wheel's vibrato is on or off on this chip

int64_t frame_of(int64_t ns) { return ns * kFmRate / 1'000'000'000; }

class FmSongStream final : public FmSong {
 public:
  FmSongStream(Song song, std::shared_ptr<const FmBank> bank, const FmCard& card)
      : song_(std::move(song)), bank_(std::move(bank)), card_(card) {
    card_.voices = std::clamp(card_.voices, 1, kFmVoices);
    card_.ceiling = std::clamp(card_.ceiling, 0, 127);
    info_.rate = kFmRate;
    info_.channels = 2;
    info_.loop_start = frame_of(song_.loop_start_ns);
    info_.loop_end = std::max(frame_of(song_.loop_end_ns), info_.loop_start + 1);
    info_.frames =
        std::max(frame_of(song_.length_ns), info_.loop_end) + int64_t{kFmTailS} * kFmRate;
  }

  int read(float* out, int frames) override {
    const auto n = static_cast<int>(std::min<int64_t>(frames, info_.frames - at_));
    for (int made = 0; made < n;) {
      while (next_ < song_.events.size() && frame_of(song_.events[next_].at_ns) <= at_)
        play(song_.events[next_++], true);
      int64_t run = n - made;
      if (next_ < song_.events.size())
        run = std::min(run, frame_of(song_.events[next_].at_ns) - at_);
      chip_.render(out + static_cast<ptrdiff_t>(made) * 2, static_cast<int>(run));
      made += static_cast<int>(run);
      at_ += run;
    }
    for (int k = 0; k < n * 2; k++) out[k] *= card_.gain;
    return std::max(n, 0);
  }

  FmChip::Setting setting(int v) const override { return chip_.setting(v); }

  bool seek(int64_t frame) override {
    if (frame < 0 || frame > info_.frames) return false;
    const bool round = frame == info_.loop_start && at_ == info_.loop_end;
    for (int v : by_age()) {
      if (round)
        let_go(v);
      else
        chip_.cut(v), slots_[static_cast<size_t>(v)] = {};
    }
    channels_ = {};
    at_ = frame;
    for (next_ = 0; next_ < song_.events.size(); next_++) {
      if (frame_of(song_.events[next_].at_ns) >= frame) break;
      play(song_.events[next_], false);
    }
    return true;
  }

 private:
  struct Channel {
    uint8_t program = 0, volume = 100, pan = 64, expression = 127, wheel = 0;
    bool pedal = false;
    int bend = kBendCentre;
    int parameter = kNoParameter;  // the one a data entry sets
    int bend_range = 2;            // half steps
  };
  struct Slot {                       // a voice of the chip and the note on it
    bool down = false, kept = false;  // struck; let go while the pedal holds it
    bool second = false;
    uint8_t channel = 0, key = 0, strength = 0, own_level = 0;
    int place = 0;       // its pitch without the bend
    uint64_t since = 0;  // when it was struck, bent or let go
  };

  void let_go(int v) {
    Slot& s = slots_[static_cast<size_t>(v)];
    if (!s.down) return;
    chip_.key(v, false);
    s.down = s.kept = false;
    s.since = ++clock_;
  }

  // Every voice `channel` has struck, the oldest first; `key` < 0 for all its keys.
  template <class F>
  void each(int channel, int key, F&& f) {
    const auto order = by_age();
    for (int k = 0; k < card_.voices; k++) {
      const int v = order[static_cast<size_t>(k)];
      const Slot& s = slots_[static_cast<size_t>(v)];
      if (s.down && s.channel == channel && (key < 0 || s.key == key)) f(v);
    }
  }

  void tune(int v) {
    const Slot& s = slots_[static_cast<size_t>(v)];
    const Channel& c = channels_[s.channel];
    const int levels = (c.bend >> 7) - (kBendCentre >> 7);  // 64 of them are the whole way
    const FmPitch to = card_.driver->pitch(s.place + levels * c.bend_range / 2);
    chip_.pitch(v, to.number, to.octave);
  }

  // The card's voices from the one longest as it is to the newest.
  std::array<int, kFmVoices> by_age() const {
    std::array<int, kFmVoices> order{};
    for (int v = 0; v < kFmVoices; v++) order[static_cast<size_t>(v)] = v;
    std::sort(order.begin(), order.begin() + card_.voices, [&](int a, int b) {
      return std::pair{slots_[static_cast<size_t>(a)].since, a} <
             std::pair{slots_[static_cast<size_t>(b)].since, b};
    });
    return order;
  }

  // A bend makes its voices the newest, in the order they were.
  void bend(int channel) {
    each(channel, -1, [&](int v) {
      tune(v);
      slots_[static_cast<size_t>(v)].since = ++clock_;
    });
  }

  void weigh(int v) {
    const Slot& s = slots_[static_cast<size_t>(v)];
    const Channel& c = channels_[s.channel];
    const int volume = std::min(c.volume * c.expression / 127, card_.ceiling);
    chip_.level(v, card_.driver->level(s.own_level, s.strength, volume));
  }

  void place(int v) {
    const Slot& s = slots_[static_cast<size_t>(v)];
    const int pan = card_.stereo ? channels_[s.channel].pan : 64;
    chip_.sides(v, pan < 85, pan > 42);
  }

  // The voice the next note takes (fm_song.hpp § VOICES): a silent one, or with none the one that
  // gives way, or -1 for a second voice.
  int take(bool second) const {
    const auto order = by_age();
    std::array<FmSounding, kFmVoices> sounding{};
    for (size_t k = 0; k < static_cast<size_t>(card_.voices); k++) {
      const Slot& s = slots_[static_cast<size_t>(order[k])];
      if (!s.down) return order[k];
      sounding[k] = {.channel = s.channel, .second = s.second};
    }
    if (second) return -1;
    return order[card_.driver->gives_way(
        std::span(sounding).first(static_cast<size_t>(card_.voices)))];
  }

  void strike(const SongEvent& e) {
    const bool drums = e.channel == kDrumChannel;
    const FmInstrument* of =
        drums ? bank_->drum(e.key) : &bank_->program(channels_[e.channel].program);
    if (!of) return;
    for (size_t part = 0; part < (of->doubled ? 2u : 1u); part++) {
      const int v = take(part == 1);
      if (v < 0) return;
      let_go(v);
      int note = of->note;  // an instrument's own pitch may lie above the card's notes
      if (!of->fixed) {
        note = (drums ? kLooseDrum : e.key) + of->offset[part];
        while (note < 0) note += 12;
        while (note >= kNotes) note -= 12;
      }
      slots_[static_cast<size_t>(v)] = {
          .down = true,
          .second = part == 1,
          .channel = e.channel,
          .key = e.key,
          .strength = static_cast<uint8_t>(e.value),
          .own_level = of->voices[part].carrier.level,
          .place = (note + 2) * kFmNoteParts + (part == 1 ? of->detune : 0),
          .since = ++clock_};
      chip_.patch(v, of->voices[part]);
      chip_.wobble(v, channels_[e.channel].wheel >= kWheelOn);
      tune(v);
      weigh(v);
      place(v);
      chip_.key(v, true);
    }
  }

  void control(const SongEvent& e) {
    Channel& c = channels_[e.channel];
    const auto value = static_cast<uint8_t>(e.value);
    const bool newer = e.key == controller::kModulation || e.key == controller::kExpression ||
                       e.key == controller::kSustain;
    if (newer && song_.format == SongFormat::mus) return;
    switch (e.key) {
      case controller::kModulation:
        c.wheel = value;
        each(e.channel, -1, [&](int v) { chip_.wobble(v, value >= kWheelOn); });
        break;
      case controller::kVolume:
        c.volume = value;
        each(e.channel, -1, [&](int v) { weigh(v); });
        break;
      case controller::kExpression:
        c.expression = value;
        each(e.channel, -1, [&](int v) { weigh(v); });
        break;
      case controller::kPan:
        c.pan = value;
        each(e.channel, -1, [&](int v) { place(v); });
        break;
      case controller::kSustain:
        c.pedal = value >= 64;
        if (c.pedal) break;
        each(e.channel, -1, [&](int v) {
          if (slots_[static_cast<size_t>(v)].kept) let_go(v);
        });
        break;
      case controller::kParameterLow:
        c.parameter = (c.parameter & 0x3f80) | value;
        break;
      case controller::kParameterHigh:
        c.parameter = (c.parameter & 0x7f) | value << 7;
        break;
      case controller::kDataEntry:
        if (c.parameter != 0) break;  // 0: how far the bend goes
        c.bend_range = std::min<int>(value, 24);
        bend(e.channel);
        break;
      case controller::kSoundsOff:
      case controller::kNotesOff:
        each(e.channel, -1, [&](int v) { let_go(v); });
        break;
      case controller::kReset:  // as the standard has it: the volume, the pan and the program stay
        c.expression = 127;
        c.wheel = 0;
        c.pedal = false;
        c.bend = kBendCentre;
        c.parameter = kNoParameter;
        each(e.channel, -1, [&](int v) {
          chip_.wobble(v, false);
          weigh(v);
          tune(v);
          if (slots_[static_cast<size_t>(v)].kept) let_go(v);
        });
        break;
      default:
        break;
    }
  }

  // `heard` is false while a seek sets the channels: no note is struck then.
  void play(const SongEvent& e, bool heard) {
    Channel& c = channels_[e.channel];
    switch (e.kind) {
      case SongEventKind::note_on:
        if (heard) strike(e);
        break;
      case SongEventKind::note_off:
        each(e.channel, e.key, [&](int v) {
          if (c.pedal)
            slots_[static_cast<size_t>(v)].kept = true;
          else
            let_go(v);
        });
        break;
      case SongEventKind::program:
        c.program = e.key;
        break;
      case SongEventKind::bend:
        c.bend = e.value;
        bend(e.channel);
        break;
      case SongEventKind::control:
        control(e);
        break;
    }
  }

  Song song_;
  std::shared_ptr<const FmBank> bank_;
  FmCard card_;
  FmChip chip_;
  std::array<Channel, kSongChannels> channels_;
  std::array<Slot, kFmVoices> slots_;
  size_t next_ = 0;
  int64_t at_ = 0;
  uint64_t clock_ = 0;
};

}  // namespace

std::unique_ptr<FmSong> open_fm_song(Song song, std::shared_ptr<const FmBank> bank,
                                     const FmCard& card) {
  return std::make_unique<FmSongStream>(std::move(song), std::move(bank), card);
}

}  // namespace ge::audio
