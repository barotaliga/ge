// A sound file told apart by its content and read (sound_file.hpp): the WAV and FLAC streams, the
// loop tags, and the whole-file reads over any of the four.
//
// ge:summary Sound files told apart, the WAV and FLAC streams, loop tags, the whole-file reads
// ge:keywords sound-file open_sound sound_format loop-tags stand-in wav-stream flac-stream to_stereo
// ge:skill audio
// ge:test tests/audio_sound_file_test.cpp
#include "audio/sound_file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>

#include "audio/flac.hpp"
#include "audio/wav_layout.hpp"

namespace ge::audio {

namespace {

constexpr std::array<std::string_view, 4> kEndings = {".wav", ".flac", ".ogg", ".mp3"};
constexpr int kPiece = 4096;  // frames a whole-file read takes at a time

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool same(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
                                            [](char x, char y) { return lower(x) == lower(y); });
}

// The ending `name` has of the four, or "".
std::string_view ending_of(std::string_view name) {
  for (std::string_view e : kEndings)
    if (name.size() > e.size() && same(name.substr(name.size() - e.size()), e)) return e;
  return {};
}

bool begins(std::span<const uint8_t> b, std::string_view mark, size_t at = 0) {
  return b.size() >= at + mark.size() && std::memcmp(b.data() + at, mark.data(), mark.size()) == 0;
}

// Whether an MPEG audio layer III frame's header is at `p`.
bool mp3_frame(const uint8_t* p) {
  return p[0] == 0xff && (p[1] & 0xe6) == 0xe2 && (p[1] & 0x18) != 0x08 && (p[2] & 0xf0) != 0xf0 &&
         (p[2] & 0x0c) != 0x0c;
}

class WavStream final : public SoundStream {
 public:
  WavStream(const WavLayout& w) : w_(w) {
    info_.format = SoundFormat::wav;
    info_.rate = w.rate;
    info_.channels = w.channels;
    info_.frames = w.frames;
    info_.loop_start = w.loop_start;
    info_.loop_end = w.loop_end;
  }
  int read(float* out, int frames) override {
    const auto n = static_cast<int>(std::min<int64_t>(frames, w_.frames - at_));
    for (int64_t i = 0; i < int64_t{n} * w_.channels; i++)
      out[i] = w_.sample(at_ * w_.channels + i);
    at_ += n;
    return n;
  }
  bool seek(int64_t frame) override {
    if (frame < 0 || frame > w_.frames) return false;
    at_ = frame;
    return true;
  }

 private:
  WavLayout w_;
  int64_t at_ = 0;
};

class FlacStream final : public SoundStream {
 public:
  explicit FlacStream(std::span<const uint8_t> bytes) : reader_(bytes) {}
  bool open(std::string* error) {
    if (!reader_.open(error)) return false;
    const FlacInfo& f = reader_.info();
    if (f.rate <= 0 || f.bits < 4) {
      *error = "the FLAC file holds no playable audio; next: export it again";
      return false;
    }
    info_.format = SoundFormat::flac;
    info_.rate = f.rate;
    info_.channels = f.channels;
    info_.frames = static_cast<int64_t>(f.frames);
    scale_ = 1.0f / static_cast<float>(int64_t{1} << (f.bits - 1));
    // A file written by a program that could not go back to note its length: counted.
    while (f.frames == 0) {
      block_.clear();
      const int n = reader_.next(block_, error);
      if (n < 0) return false;
      if (n == 0) break;
      info_.frames += n;
    }
    block_.clear();
    if (f.frames == 0 && !reader_.seek(0, error)) return false;
    loop_from(f.tags);
    return true;
  }
  int read(float* out, int frames) override {
    const auto ch = static_cast<size_t>(info_.channels);
    int done = 0;
    while (done < frames) {
      if (used_ == block_.size()) {
        block_.clear();
        used_ = 0;
        std::string error;
        if (reader_.next(block_, &error) <= 0) break;
      }
      const size_t n = std::min(static_cast<size_t>(frames - done) * ch, block_.size() - used_);
      for (size_t i = 0; i < n; i++)
        out[static_cast<size_t>(done) * ch + i] = static_cast<float>(block_[used_ + i]) * scale_;
      used_ += n;
      done += static_cast<int>(n / ch);
    }
    return done;
  }
  bool seek(int64_t frame) override {
    block_.clear();
    used_ = 0;
    std::string error;
    return frame >= 0 && reader_.seek(static_cast<uint64_t>(frame), &error);
  }

 private:
  void loop_from(const detail::Tags& tags) { detail::loop_from_tags(tags, info_); }
  FlacReader reader_;
  std::vector<int32_t> block_;
  size_t used_ = 0;
  float scale_ = 1;
};

std::string line(std::string_view where, const std::string& why) {
  return std::string(where) + ": " + why;
}

}  // namespace

SoundFormat sound_format(std::span<const uint8_t> b) {
  if (begins(b, "RIFF") && begins(b, "WAVE", 8)) return SoundFormat::wav;
  if (begins(b, "fLaC")) return SoundFormat::flac;
  if (begins(b, "OggS")) return SoundFormat::ogg;
  if (begins(b, "ID3")) {  // tags before the sound: an MP3's, or a FLAC some program put them on
    if (b.size() < 10) return SoundFormat::none;
    const size_t size = size_t(b[6] & 0x7f) << 21 | size_t(b[7] & 0x7f) << 14 |
                        size_t(b[8] & 0x7f) << 7 | size_t(b[9] & 0x7f);
    return begins(b, "fLaC", 10 + size) ? SoundFormat::flac : SoundFormat::mp3;
  }
  // No tag and no mark of its own: a frame's header, after the few bytes of nothing some have.
  for (size_t i = 0; i + 4 <= b.size() && i < 2048; i++) {
    if (mp3_frame(b.data() + i)) return SoundFormat::mp3;
    if (b[i] != 0) break;
  }
  return SoundFormat::none;
}

bool is_sound_name(std::string_view name) { return !ending_of(name).empty(); }

std::vector<std::string> sound_names(std::string_view name) {
  std::vector<std::string> out{std::string(name)};
  const std::string_view has = ending_of(name);
  if (has.empty()) return out;
  const std::string_view stem = name.substr(0, name.size() - has.size());
  for (std::string_view e : kEndings)
    if (e != has) out.push_back(std::string(stem) + std::string(e));
  return out;
}

void detail::loop_from_tags(const Tags& tags, SoundInfo& info) {
  const auto number = [&](std::string_view a, std::string_view b) -> int64_t {
    for (const auto& [name, value] : tags) {
      if (!same(name, a) && !same(name, b)) continue;
      int64_t v = -1;
      const auto r = std::from_chars(value.data(), value.data() + value.size(), v);
      if (r.ec == std::errc() && v >= 0) return v;
    }
    return -1;
  };
  const int64_t start = number("LOOPSTART", "LOOP_START");
  const int64_t length = number("LOOPLENGTH", "LOOP_LENGTH");
  int64_t end = number("LOOPEND", "LOOP_END");
  if (start < 0 || start >= info.frames) return;
  if (length > 0) end = length < info.frames - start ? start + length : info.frames;
  if (end < 0 || end > info.frames) end = info.frames;
  if (end <= start) return;
  info.loop_start = start;
  info.loop_end = end;
}

std::unique_ptr<SoundStream> open_sound(std::span<const uint8_t> bytes, std::string_view where,
                                        std::string* error) {
  std::string why;
  std::unique_ptr<SoundStream> out;
  switch (sound_format(bytes)) {
    case SoundFormat::wav: {
      WavLayout w;
      if (!find_wav(bytes, where, &w, error)) return nullptr;
      return std::make_unique<WavStream>(w);
    }
    case SoundFormat::flac: {
      size_t at = 0;
      while (!begins(bytes, "fLaC", at)) at++;  // past the tags `sound_format` saw it behind
      auto f = std::make_unique<FlacStream>(bytes.subspan(at));
      if (f->open(&why)) out = std::move(f);
      break;
    }
    case SoundFormat::ogg:
      out = detail::open_ogg(bytes, &why);
      break;
    case SoundFormat::mp3:
      out = detail::open_mp3(bytes, &why);
      break;
    case SoundFormat::none:
      why = "not a sound file this reads; next: save it as WAV, FLAC, OGG (Vorbis) or MP3";
      break;
  }
  if (!out && error) *error = line(where, why);
  return out;
}

std::vector<uint8_t> wav_as_flac(std::span<const uint8_t> bytes) {
  WavLayout w;
  if (sound_format(bytes) != SoundFormat::wav || !find_wav(bytes, "", &w, nullptr)) return {};
  const int bits = w.kind == WavLayout::Kind::pcm16   ? 16
                   : w.kind == WavLayout::Kind::pcm24 ? 24
                                                      : 0;
  // The rates a FLAC's header has room for.
  if (bits == 0 || w.channels > 8 || w.rate > 655350 || w.frames == 0) return {};
  std::vector<int32_t> samples(static_cast<size_t>(w.frames * w.channels));
  const auto full = static_cast<float>(int64_t{1} << (bits - 1));  // exact: a float holds 24 bits
  for (size_t i = 0; i < samples.size(); i++)
    samples[i] = static_cast<int32_t>(w.sample(static_cast<int64_t>(i)) * full);
  detail::Tags tags;
  if (w.loop_start >= 0)
    tags = {{"LOOPSTART", std::to_string(w.loop_start)},
            {"LOOPLENGTH", std::to_string(w.loop_end - w.loop_start)}};
  std::vector<uint8_t> out = flac_encode(samples, w.channels, w.rate, bits, tags);
  if (out.size() >= bytes.size()) out.clear();
  return out;
}

void to_stereo(const SoundInfo& info, const float* in, int frames, float* out) {
  const int ch = info.channels;
  if (ch == 1) {
    for (int i = 0; i < frames; i++) out[2 * i] = out[2 * i + 1] = in[i];
    return;
  }
  if (ch == 2) {
    std::copy(in, in + 2 * static_cast<ptrdiff_t>(frames), out);
    return;
  }
  // Vorbis puts the centre second where it has three channels or five and more.
  const int right = info.format == SoundFormat::ogg && (ch == 3 || ch >= 5) ? 2 : 1;
  const float share = 1.0f / (1.0f + 0.5f * static_cast<float>(ch - 2));
  for (int i = 0; i < frames; i++, in += ch) {
    float rest = 0;
    for (int c = 1; c < ch; c++)
      if (c != right) rest += in[c];
    out[2 * i] = (in[0] + 0.5f * rest) * share;
    out[2 * i + 1] = (in[right] + 0.5f * rest) * share;
  }
}

namespace {

// Every frame of `s` handed to `take(samples, frames)` a piece at a time; false when the file is
// too long or ends before it said it would.
bool read_all(SoundStream& s, std::string_view where, double most_seconds, std::string* error,
              const auto& take) {
  const SoundInfo& info = s.info();
  const auto refuse = [&](const std::string& why) {
    if (error) *error = line(where, why);
    return false;
  };
  const auto most = static_cast<int64_t>(most_seconds * info.rate);
  const std::string too_long = "it is longer than " +
                               std::to_string(static_cast<int>(most_seconds / 60)) +
                               " minutes, the most a sound read whole may be; next: cut it";
  if (info.frames > most) return refuse(too_long);
  std::vector<float> piece(static_cast<size_t>(kPiece) * static_cast<size_t>(info.channels));
  int64_t at = 0;
  for (int n = 0; (n = s.read(piece.data(), kPiece)) > 0; at += n) {
    if (at + n > most) return refuse(too_long);
    take(piece.data(), n);
  }
  if (at < info.frames || at == 0)
    return refuse("the file is damaged or cut short: " + std::to_string(at) + " of its " +
                  std::to_string(info.frames) +
                  " frames read; next: take it again from where it came");
  return true;
}

void name_loop(const SoundInfo& info, Pcm& p) {
  p.rate = info.rate;
  p.loop_start = info.loop_start;
  p.loop_end = info.loop_end;
}

}  // namespace

bool read_sound_mono(std::span<const uint8_t> bytes, std::string_view where, Pcm* out,
                     std::string* error, double most_seconds) {
  if (sound_format(bytes) == SoundFormat::wav) return read_wav(bytes, where, out, error);
  const auto s = open_sound(bytes, where, error);
  if (!s) return false;
  const int ch = s->info().channels;
  const float mix = 1.0f / static_cast<float>(ch);
  Pcm p;
  name_loop(s->info(), p);
  if (!read_all(*s, where, most_seconds, error, [&](const float* x, int n) {
        for (int i = 0; i < n; i++, x += ch) {
          float sum = 0;
          for (int c = 0; c < ch; c++) sum += x[c];
          p.samples.push_back(ch == 1 ? sum : sum * mix);
        }
      }))
    return false;
  *out = std::move(p);
  return true;
}

bool read_sound_channels(std::span<const uint8_t> bytes, std::string_view where,
                         std::vector<Pcm>* out, std::string* error, double most_seconds) {
  const auto s = open_sound(bytes, where, error);
  if (!s) return false;
  const SoundInfo& info = s->info();
  std::vector<Pcm> sides(info.channels == 1 ? 1 : 2);
  for (Pcm& p : sides) name_loop(info, p);
  std::vector<float> lr(static_cast<size_t>(kPiece) * 2);
  if (!read_all(*s, where, most_seconds, error, [&](const float* x, int n) {
        to_stereo(info, x, n, lr.data());
        for (size_t c = 0; c < sides.size(); c++)
          for (int i = 0; i < n; i++)
            sides[c].samples.push_back(lr[2 * static_cast<size_t>(i) + c]);
      }))
    return false;
  *out = std::move(sides);
  return true;
}

}  // namespace ge::audio
