// Sound files of every kind (engine/audio/sound_file.hpp): the same half second of two tones as a
// WAV, a FLAC, an OGG and an MP3, told apart by content, each the length it was made with and the
// tones it was made of, round its loop without a gap; what is no such file, or a damaged one,
// refused or cut short and never read past.
//
// ge:summary Tests WAV, FLAC, OGG and MP3 read by content: length, tones, loops, tags, damage
// ge:keywords test sound-file wav flac ogg mp3 loop tags seek damaged fuzz stand-in stereo
// ge:skill audio testing
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "audio/flac.hpp"
#include "audio/sound_file.hpp"
#include "check.hpp"

namespace audio = ge::audio;
using Bytes = std::vector<uint8_t>;

namespace {

constexpr double kTurn = 6.283185307179586;
constexpr int kFrames = 22050, kLoopAt = 4410, kLoopFor = 13230;

// What every fixture was made of: 440 Hz on the left, 880 Hz at half of it on the right, 44.1 kHz.
double left(int64_t i) { return 0.5 * std::sin(kTurn * 440 * double(i) / 44100); }
double right(int64_t i) { return 0.25 * std::sin(kTurn * 880 * double(i) / 44100); }

Bytes fixture(const std::string& name) {
  std::ifstream in(ge::test::root_path(("tests/golden/sound_files/" + name).c_str()),
                   std::ios::binary);
  Bytes b{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  CHECK_MSG(!b.empty(), name);
  return b;
}

std::vector<int32_t> tones() {
  std::vector<int32_t> s;
  for (int i = 0; i < kFrames; i++) {
    s.push_back(int32_t(std::lround(left(i) * 32767)));
    s.push_back(int32_t(std::lround(right(i) * 32767)));
  }
  return s;
}

// A stereo WAV of 16 or 24 bits with its loop in a sampler chunk.
Bytes wav(int bits) {
  Bytes b;
  const auto text = [&](const char* t) { b.insert(b.end(), t, t + 4); };
  const auto put = [&](uint32_t v, int n) {
    for (int k = 0; k < n; k++) b.push_back(uint8_t(v >> (8 * k)));
  };
  const std::vector<int32_t> s = tones();
  const uint32_t width = uint32_t(bits) / 8, data = uint32_t(s.size()) * width;
  text("RIFF"), put(36 + 68 + data, 4), text("WAVE"), text("fmt "), put(16, 4);
  put(1, 2), put(2, 2), put(44100, 4), put(44100 * 2 * width, 4), put(2 * width, 2);
  put(uint32_t(bits), 2);
  text("smpl"), put(60, 4);
  for (int k = 0; k < 7; k++) put(0, 4);
  put(1, 4), put(0, 4), put(0, 4), put(0, 4);
  put(kLoopAt, 4), put(kLoopAt + kLoopFor - 1, 4), put(0, 4), put(0, 4);
  text("data"), put(data, 4);
  for (const int32_t v : s) put(uint32_t(v) << (bits - 16), int(width));
  return b;
}

Bytes flac() {
  return audio::flac_encode(tones(), 2, 44100, 16, {{"LoopStart", "4410"}, {"LOOPEND", "17640"}});
}

struct Kind {
  const char* name;
  audio::SoundFormat format;
  Bytes bytes;
  double off;  // how far a sample may be from the tone
};
std::vector<Kind> kinds() {
  using F = audio::SoundFormat;
  return {{"a.wav", F::wav, wav(16), 1e-4},
          {"b.wav", F::wav, wav(24), 1e-4},
          {"c.flac", F::flac, flac(), 1e-4},
          {"d.ogg", F::ogg, fixture("two_tones.ogg"), 0.04},
          {"e.mp3", F::mp3, fixture("two_tones.mp3"), 0.04}};
}

}  // namespace

TEST(four_formats_give_the_same_half_second) {
  for (const Kind& k : kinds()) {
    std::string error;
    CHECK_MSG(audio::sound_format(k.bytes) == k.format, k.name);
    // The name says nothing: a renamed file reads the same.
    const auto s = audio::open_sound(k.bytes, "renamed.wav", &error);
    CHECK_MSG(s != nullptr, k.name + error);
    if (!s) continue;
    const audio::SoundInfo& i = s->info();
    CHECK_MSG(i.rate == 44100 && i.channels == 2, k.name);
    CHECK_MSG(i.frames == kFrames, std::string(k.name) + " " + std::to_string(i.frames));
    CHECK_MSG(i.loop_start == kLoopAt && i.loop_end == kLoopAt + kLoopFor, k.name);
    // Read in uneven pieces, then again from the loop's start as a loop does.
    std::vector<float> out(size_t{kFrames} * 2 + 2000);
    int got = 0;
    for (int n = 1; n > 0 && got < kFrames;)
      got += n = s->read(out.data() + size_t(got) * 2, std::min(777, kFrames - got));
    CHECK_MSG(got == kFrames, std::string(k.name) + " " + std::to_string(got));
    CHECK_MSG(s->read(out.data() + size_t(got) * 2, 100) == 0, k.name);
    double worst = 0;
    for (int f = 300; f < kFrames - 300; f++)
      worst = std::max({worst, std::fabs(out[size_t(f) * 2] - left(f)),
                        std::fabs(out[size_t(f) * 2 + 1] - right(f))});
    CHECK_MSG(worst < k.off, std::string(k.name) + " off by " + std::to_string(worst));
    for (const int at : {kLoopAt, 12345, 0, kLoopAt}) {
      std::vector<float> again(4000);
      CHECK_MSG(s->seek(at) && s->read(again.data(), 2000) == 2000, k.name);
      float far = 0;
      for (size_t f = 0; f < 4000; f++)
        far = std::max(far, std::fabs(again[f] - out[size_t(at) * 2 + f]));
      CHECK_MSG(far < 1e-4f, std::string(k.name) + " at " + std::to_string(at));
    }
    CHECK_MSG(!s->seek(kFrames + 1) && !s->seek(-1), k.name);
  }
}

TEST(a_whole_sound_mono_or_left_and_right) {
  for (const Kind& k : kinds()) {
    audio::Pcm mono;
    std::vector<audio::Pcm> both;
    std::string error;
    CHECK_MSG(audio::read_sound_mono(k.bytes, k.name, &mono, &error), error);
    CHECK_MSG(audio::read_sound_channels(k.bytes, k.name, &both, &error), error);
    CHECK_MSG(mono.frames() == kFrames && mono.loop_start == kLoopAt, k.name);
    CHECK_MSG(both.size() == 2 && both[1].frames() == kFrames && both[1].rate == 44100, k.name);
    CHECK_MSG(std::fabs(mono.samples[5000] - (left(5000) + right(5000)) / 2) < k.off, k.name);
    CHECK_MSG(std::fabs(both[1].samples[5000] - right(5000)) < k.off, k.name);
    if (k.format == audio::SoundFormat::wav) continue;  // it is as long as it is: nothing unpacks
    CHECK_MSG(!audio::read_sound_mono(k.bytes, k.name, &mono, &error, 0.2), k.name);  // too long
    CHECK_MSG(error.rfind(k.name, 0) == 0, error);
  }
}

TEST(a_wav_is_kept_as_a_smaller_flac_of_the_same_numbers) {
  for (const int bits : {16, 24}) {
    const Bytes from = wav(bits), to = audio::wav_as_flac(from);
    CHECK(!to.empty() && to.size() < from.size());
    std::vector<audio::Pcm> a, b;
    CHECK(audio::read_sound_channels(from, "a", &a, nullptr));
    CHECK(audio::read_sound_channels(to, "b", &b, nullptr));
    CHECK(a[0].samples == b[0].samples && a[1].samples == b[1].samples);
    CHECK(b[0].loop_start == a[0].loop_start && b[0].loop_end == a[0].loop_end);
  }
  CHECK(audio::wav_as_flac(flac()).empty() && audio::wav_as_flac(Bytes{1, 2, 3}).empty());
}

TEST(names_a_sound_may_be_kept_under) {
  using Names = std::vector<std::string>;
  CHECK(audio::sound_names("a/b.WAV") == (Names{"a/b.WAV", "a/b.flac", "a/b.ogg", "a/b.mp3"}));
  CHECK(audio::sound_names("t.ogg") == (Names{"t.ogg", "t.wav", "t.flac", "t.mp3"}));
  CHECK(audio::sound_names("x.cfg") == Names{"x.cfg"} && audio::sound_names("") == Names{""});
  CHECK(audio::is_sound_name("x.Mp3") && !audio::is_sound_name("mp3"));
}

TEST(what_is_no_sound_file_is_refused_with_its_name) {
  std::string error;
  CHECK(!audio::open_sound(Bytes{}, "empty.ogg", &error) && error.rfind("empty.ogg", 0) == 0);
  CHECK(!audio::open_sound(Bytes(5000, 'x'), "text.mp3", &error));
  CHECK(!audio::open_sound(Bytes(5000, 0), "zero.mp3", &error));
  CHECK(!audio::open_sound(fixture("opus.ogg"), "new.ogg", &error));
  CHECK_MSG(error.find("Opus") != std::string::npos, error);
}

// Every format with bytes changed and ends cut off: refused or played as far as it goes.
TEST(damaged_files_are_never_read_past) {
  uint32_t r = 12345;
  const auto next = [&r] { return r = r * 1664525u + 1013904223u, r >> 8; };
  for (const Kind& k : kinds()) {
    for (int round = 0; round < 60; round++) {
      Bytes b = k.bytes;
      if (round % 3 == 0) b.resize(next() % b.size());
      const size_t near =
          round % 2 ? b.size() : std::min<size_t>(b.size(), 400);  // the header more
      for (int n = 0; n < 1 + round % 7 && near > 0; n++) b[next() % near] = uint8_t(next());
      const auto s = audio::open_sound(b, k.name, nullptr);
      if (!s) continue;
      CHECK(s->info().rate > 0 && s->info().channels > 0);
      std::vector<float> out(size_t{1000} * size_t(s->info().channels));
      for (int n = 0; n < 60 && s->read(out.data(), 1000) > 0; n++) {
      }
      if (s->seek(s->info().frames / 2)) s->read(out.data(), 1000);
    }
  }
}
