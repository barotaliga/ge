// A song on the FM card (engine/audio/fm_song.hpp): notes at their pitch and time, a tenth note
// among nine voices taking the highest channel's, a loop joined with its last
// notes ringing and nothing silent between, the render's bits held by a golden; and the music
// player playing a song with a bank and refusing one without.
//
// ge:summary Tests songs on the FM card: time, pitch, voices shared, pan, seamless loop, golden
// ge:keywords test fm song stream loop seamless golden voice steal pan music-player instruments
// ge:skill audio testing
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "audio/fm_song.hpp"
#include "audio/music.hpp"
#include "check.hpp"
#include "golden.hpp"

using namespace ge::audio;

namespace {

// Every program a plain tone that holds, but 1: bent, and doubled a little apart.
std::shared_ptr<const FmBank> bank() {
  auto b = std::make_shared<FmBank>();
  for (FmInstrument& i : b->instruments) {
    i.offset.fill(-12);
    i.voices.fill(
        {.modulator = {.attack = 0, .level = 63}, .carrier = {.release = 8, .sustained = true}});
  }
  FmInstrument& two = b->instruments[1];
  two.voices.fill({.modulator = {.multiple = 2, .decay = 4, .sustain = 4, .level = 20},
                   .carrier = {.decay = 3, .sustain = 3, .release = 6, .vibrato = true},
                   .feedback = 3});
  two.doubled = true;
  two.detune = 3;
  return b;
}

SongEvent on(double at, int channel, int key, int loud = 127) {
  return {static_cast<int64_t>(at * 1e9), SongEventKind::note_on, static_cast<uint8_t>(channel),
          static_cast<uint8_t>(key), static_cast<uint16_t>(loud)};
}
SongEvent off(double at, int channel, int key) {
  return {static_cast<int64_t>(at * 1e9), SongEventKind::note_off, static_cast<uint8_t>(channel),
          static_cast<uint8_t>(key), 0};
}
SongEvent set(double at, int channel, int which, int value) {
  return {static_cast<int64_t>(at * 1e9), SongEventKind::control, static_cast<uint8_t>(channel),
          static_cast<uint8_t>(which), static_cast<uint16_t>(value)};
}

Song song(std::vector<SongEvent> events, double length) {
  const auto ns = static_cast<int64_t>(length * 1e9);
  return {SongFormat::midi, std::move(events), ns, 0, ns};
}

std::vector<float> read(SoundStream& s, double seconds) {
  std::vector<float> v(static_cast<size_t>(seconds * kFmRate) * 2);
  CHECK(s.read(v.data(), static_cast<int>(v.size() / 2)) == static_cast<int>(v.size() / 2));
  return v;
}

float loud(const std::vector<float>& v, size_t side = 0) {
  double sum = 0;
  for (size_t k = side; k < v.size(); k += 2) sum += static_cast<double>(v[k]) * v[k];
  return static_cast<float>(std::sqrt(sum * 2 / static_cast<double>(v.size())));
}

int rises(const std::vector<float>& v) {
  int n = 0;
  for (size_t k = 2; k < v.size(); k += 2) n += v[k - 2] < 0 && v[k] >= 0;
  return n;
}

}  // namespace

TEST(a_note_is_heard_at_its_time_and_pitch_as_loud_as_its_channel_says) {
  const auto s = open_fm_song(song({set(0, 0, controller::kVolume, 127), on(0.5, 0, 69),
                                    set(1.5, 0, controller::kVolume, 64), off(2.5, 0, 69)},
                                   3),
                              bank());
  CHECK(loud(read(*s, 0.499)) == 0.0f);
  read(*s, 0.01);
  const std::vector<float> a = read(*s, 0.9);
  CHECK_MSG(std::abs(rises(a) - 396) <= 2, std::to_string(rises(a)));
  read(*s, 0.1);
  const float half = loud(read(*s, 0.9)) / loud(a);  // 19 steps of 0.75 dB
  CHECK_MSG(std::abs(half - 0.194f) < 0.02f, std::to_string(half));
  read(*s, 0.4);
  CHECK_MSG(loud(read(*s, 0.1)) < loud(a) / 30, "the note was not let go");
}

TEST(with_every_voice_in_use_the_highest_channels_note_makes_room) {
  std::vector<SongEvent> e;
  e.reserve(10);
  for (int k = 0; k < 9; k++)
    e.push_back(on(0.1 * k, k == 0 ? 5 : 0, 40 + k * 2, k == 0 ? 127 : 1));
  e.push_back(on(1, 0, 90, 1));
  const auto s = open_fm_song(song(e, 2), bank());
  read(*s, 0.05);
  const float first = loud(read(*s, 0.9));
  read(*s, 0.1);
  CHECK(loud(read(*s, 0.5)) < first / 10);  // the loud first one is gone
}

TEST(the_later_card_puts_a_channel_on_its_side) {
  for (bool stereo : {false, true}) {
    const auto s = open_fm_song(song({set(0, 0, controller::kPan, 0), on(0, 0, 60)}, 1), bank(),
                                {.voices = 18, .stereo = stereo});
    const std::vector<float> v = read(*s, 0.5);
    CHECK(loud(v, 0) > 0.1f);
    CHECK((loud(v, 1) == 0) == stereo);
  }
}

TEST(a_loop_goes_round_with_its_last_notes_ringing_and_no_gap) {
  const auto s = open_fm_song(song({on(0, 0, 60), off(0.9, 0, 60), on(0.9, 0, 64)}, 1), bank());
  const SoundInfo& info = s->info();
  CHECK(info.loop_end == int64_t{kFmRate});
  CHECK(!s->seek(info.frames + 1));
  std::vector<float> round(static_cast<size_t>(info.loop_end) * 2);
  s->read(round.data(), kFmRate);
  const float level = loud(round);
  for (int k = 0; k < 3; k++) {
    CHECK(s->seek(info.loop_start));
    const std::vector<float> join = read(*s, 0.01);  // 500 samples from the first
    CHECK_MSG(loud(join) > level * 0.7f,
              std::to_string(loud(join)) + " of " + std::to_string(level) + " where it goes round");
    s->read(round.data(), kFmRate - static_cast<int>(join.size() / 2));
  }
  CHECK(s->seek(kFmRate / 2));  // anywhere else: silent until the next note
  CHECK(loud(read(*s, 0.39)) == 0.0f);
  CHECK(loud(read(*s, 0.1)) > 0.05f);
}

TEST(a_songs_render_is_held_by_the_golden) {
  std::vector<SongEvent> e = {{0, SongEventKind::program, 0, 1, 0},
                              set(0, 0, controller::kModulation, 100)};
  for (int k = 0; k < 12; k++) {
    e.push_back(on(0.1 * k, k % 3, 48 + k * 5 % 24, 60 + k * 5));
    e.push_back(on(0.1 * k, kDrumChannel, 35 + k));
    e.push_back({static_cast<int64_t>(0.1e9 * k + 5e7), SongEventKind::bend, 0, 0,
                 static_cast<uint16_t>(8192 + k * 300)});
  }
  const auto s = open_fm_song(song(e, 2), bank(), {.voices = 18, .stereo = true});
  const std::vector<float> v = read(*s, 2);
  uint64_t hash = 0xcbf29ce484222325;
  for (float x : v)
    for (const uint32_t b = std::bit_cast<uint32_t>(x); int k : {0, 8, 16, 24})
      hash = (hash ^ (b >> k & 255)) * 0x100000001b3;
  char hex[17];
  std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(hash));
  const auto want = ge::test::golden_words("tests/golden/audio_fm_song.txt");
  CHECK_MSG(
      want.size() == 1 && want[0][0] == hex,
      std::string("the render's hash is ") + hex +
          ", not tests/golden/audio_fm_song.txt's. If the chip or the player of songs changed "
          "on purpose, put this one there and the `music-fm` lab's --compare in the PR; "
          "otherwise a change moved the bits (skill: audio, determinism).");
}

// Songs made up for this, played by the driver of the time on its card with their commands to the
// chip recorded: what each voice was set to after every moment something changed.
TEST(a_song_sets_the_chip_as_the_driver_of_its_time_did) {
  auto bank = std::make_shared<FmBank>();
  std::unique_ptr<FmSong> song;
  std::array<FmChip::Setting, 9> want{};
  std::array<bool, 9> used{};
  std::vector<float> sound;
  std::string name;
  int64_t at = 0;
  const auto bytes_of = [](const std::string& hex) {
    std::vector<uint8_t> b(hex.size() / 2);
    for (size_t k = 0; k < b.size(); k++)
      b[k] = static_cast<uint8_t>(std::stoi(hex.substr(k * 2, 2), nullptr, 16));
    return b;
  };
  std::vector<uint8_t> file(8 + size_t{kFmInstruments} * 36);
  std::ranges::copy(std::string("#OPL_II#"), file.begin());
  for (const auto& w : ge::test::golden_words("tests/golden/audio_fm_card.txt")) {
    std::string error;
    if (w[0] == "instrument") {
      std::ranges::copy(bytes_of(w[2]), file.begin() + 8 + ptrdiff_t{std::stoi(w[1])} * 36);
    } else if (w[0] == "song") {
      name = w[1];
      CHECK_MSG(read_fm_bank(file, "bank", bank.get(), &error), error);
      Song s;
      CHECK_MSG(read_song(bytes_of(w[3]), name, &s, &error), error);
      song = open_fm_song(std::move(s), bank, {.ceiling = std::stoi(w[2])});
      want = {}, used = {}, at = 0;
    } else if (w[0] == "voice") {  // number, octave, first, second, struck
      const auto v = static_cast<size_t>(std::stoi(w[1]));
      want[v] = {std::stoi(w[2]), std::stoi(w[3]), std::stoi(w[4]), std::stoi(w[5]), w[6] == "1"};
      used[v] = true;
    } else {  // at: the milliseconds by which the lines before held
      const int64_t to = int64_t{std::stoi(w[1])} * kFmRate / 1000;
      sound.resize(static_cast<size_t>(to - at) * 2);
      CHECK(song->read(sound.data(), static_cast<int>(to - at)) == to - at);
      at = to;
      for (size_t v = 0; v < want.size(); v++) {
        const FmChip::Setting is = song->setting(static_cast<int>(v));
        const auto say = [](const FmChip::Setting& s) {
          return std::to_string(s.number) + "/" + std::to_string(s.octave) + " at " +
                 std::to_string(s.first) + "," + std::to_string(s.second) +
                 (s.struck ? " struck" : " let go");
        };
        CHECK_MSG(!used[v] || is == want[v], name + " at " + w[1] + " ms, voice " +
                                                 std::to_string(v) + ": " + say(is) +
                                                 ", the driver " + say(want[v]));
      }
    }
  }
}

TEST(the_music_player_plays_a_song_with_instruments_and_says_when_it_has_none) {
  std::vector<uint8_t> mus = {'M', 'U', 'S', 0x1a, 0, 0,    16, 0,    1,    0,   0,
                              0,   0,   0,   0,    0, 0x90, 69, 0x81, 0x0c, 0x60};
  const ge::core::FileBytes bytes{mus};
  Synth synth;
  MusicPlayer m;
  const auto wait = [&] {
    for (int k = 0; k < 2000 && !m.sounding() && !m.playing().empty(); k++) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      m.frame(synth);
    }
  };
  m.play("a.mus", bytes, true);
  wait();
  m.frame(synth);
  const std::string error = m.take_error();
  CHECK_MSG(error.find("instruments") != std::string::npos, error);
  m.instruments(bank());
  m.play("a.mus", bytes, true);
  wait();
  std::vector<float> v(size_t{2} * kRate * 5 / 2);  // two and a half rounds of a second
  for (size_t at = 0; at < v.size(); at += 960) {
    m.frame(synth);
    synth.render(v.data() + at, 480);
  }
  CHECK_MSG(m.take_error().empty() && !m.playing().empty(), "the song stopped");
  for (size_t at = 9600; at < v.size(); at += 960)
    CHECK_MSG(loud({v.begin() + static_cast<ptrdiff_t>(at),
                    v.begin() + static_cast<ptrdiff_t>(at + 960)}) > 0.05f,
              "silence at sample " + std::to_string(at / 2));
}
