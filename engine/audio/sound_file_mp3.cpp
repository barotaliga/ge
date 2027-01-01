// The MP3 half of the sound file reader (sound_file.hpp): dr_mp3 over the file in memory, less the
// silence its encoder added at both ends, with the loop an ID3v2 tag names. The only code that
// includes it.
//
// A frame of an MP3 leans on the ones before it, so a place in the middle is reached by reading up
// to it. That is done once: the decoder as it stood at the loop's start is kept, and going round
// puts it back.
//
// ge:summary MP3 read from memory by dr_mp3: padding left out, the loop's start kept, ID3v2 tags
// ge:keywords mp3 dr_mp3 open_mp3 id3v2 txxx encoder-delay padding gapless seek
// ge:skill audio
// ge:test tests/audio_sound_file_test.cpp
#include <dr_mp3.h>

#include <algorithm>
#include <array>

#include "audio/sound_file.hpp"

namespace ge::audio::detail {

namespace {

uint32_t big(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
uint32_t seven(const uint8_t* p) {  // ID3v2's sizes: seven bits a byte
  return uint32_t(p[0] & 0x7f) << 21 | uint32_t(p[1] & 0x7f) << 14 | uint32_t(p[2] & 0x7f) << 7 |
         uint32_t(p[3] & 0x7f);
}

// The plain letters of an ID3v2 text, split where it is: a loop's name and number are nothing else.
std::vector<std::string> texts(std::span<const uint8_t> b) {
  std::vector<std::string> out(1);
  if (b.empty()) return {};
  const bool wide = b[0] == 1 || b[0] == 2;  // UTF-16
  for (size_t i = 1; i + (wide ? 1 : 0) < b.size(); i += wide ? 2 : 1) {
    const int c = wide ? (b[i] == 0 ? b[i + 1] : b[i + 1] == 0 ? b[i] : -1) : b[i];
    if (c == 0)
      out.emplace_back();
    else if (c > 0 && c < 128)
      out.back().push_back(static_cast<char>(c));
  }
  return out;
}

// The ID3v2 tag's user texts (TXXX), name and value.
Tags user_texts(std::span<const uint8_t> b) {
  Tags out;
  if (b.size() < 10 || b[0] != 'I' || b[1] != 'D' || b[2] != '3' || b[3] < 3 || b[3] > 4)
    return out;
  const size_t end = std::min<size_t>(b.size(), size_t{10} + seven(&b[6]));
  size_t at = 10;
  if (b[5] & 0x40) {  // an extended header
    if (at + 4 > end) return out;
    at += b[3] == 4 ? seven(&b[at]) : size_t{4} + big(&b[at]);
  }
  while (at + 10 <= end && b[at] != 0) {
    const size_t size = b[3] == 4 ? seven(&b[at + 4]) : big(&b[at + 4]);
    if (size > end - at - 10) break;
    if (b[at] == 'T' && b[at + 1] == 'X' && b[at + 2] == 'X' && b[at + 3] == 'X') {
      const std::vector<std::string> t = texts(b.subspan(at + 10, size));
      if (t.size() > 1) out.emplace_back(t[0], t[1]);
    }
    at += 10 + size;
  }
  return out;
}

class Mp3Stream final : public SoundStream {
 public:
  Mp3Stream() = default;
  Mp3Stream(const Mp3Stream&) = delete;
  Mp3Stream& operator=(const Mp3Stream&) = delete;
  ~Mp3Stream() override {
    if (opened_) drmp3_uninit(&mp3_);
  }

  bool open(std::span<const uint8_t> bytes, std::string* error) {
    opened_ = drmp3_init_memory(&mp3_, bytes.data(), bytes.size(), nullptr) != 0;
    const auto frames = opened_ ? static_cast<int64_t>(drmp3_get_pcm_frame_count(&mp3_)) : 0;
    if (!opened_ || mp3_.channels < 1 || mp3_.sampleRate < 1 || frames <= 0) {
      *error = "the MP3 file holds no sound that reads; next: save it again";
      return false;
    }
    info_.format = SoundFormat::mp3;
    info_.rate = static_cast<int>(mp3_.sampleRate);
    info_.channels = static_cast<int>(mp3_.channels);
    info_.frames = frames;
    loop_from_tags(user_texts(bytes), info_);
    // The loop's start reached now, while nothing waits for it.
    return info_.loop_start <= 0 || (seek(info_.loop_start) && seek(0)) || seek(0);
  }

  int read(float* out, int frames) override {
    const auto want = static_cast<int>(std::min<int64_t>(frames, info_.frames - at_));
    if (want <= 0) return 0;
    const auto n =
        static_cast<int>(drmp3_read_pcm_frames_f32(&mp3_, static_cast<drmp3_uint64>(want), out));
    at_ += n;
    return n;
  }

  bool seek(int64_t frame) override {
    if (frame < 0 || frame > info_.frames) return false;
    if (kept_ && frame == kept_at_) {
      mp3_ = *kept_;
      at_ = frame;
      return true;
    }
    if (frame < at_ || frame == 0) {
      if (!drmp3_seek_to_pcm_frame(&mp3_, 0)) return false;
      at_ = 0;
    }
    std::array<float, size_t{1024} * 2> met;
    while (at_ < frame)
      if (read(met.data(), static_cast<int>(std::min<int64_t>(1024, frame - at_))) <= 0)
        return false;
    // A decoder over memory owns nothing on the heap, so a copy of it is its state.
    if (frame > 0 && frame == info_.loop_start && mp3_.pData == nullptr) {
      kept_ = std::make_unique<drmp3>(mp3_);
      kept_at_ = frame;
    }
    return true;
  }

 private:
  drmp3 mp3_{};
  bool opened_ = false;
  int64_t at_ = 0;
  std::unique_ptr<drmp3> kept_;
  int64_t kept_at_ = 0;
};

}  // namespace

std::unique_ptr<SoundStream> open_mp3(std::span<const uint8_t> bytes, std::string* error) {
  auto s = std::make_unique<Mp3Stream>();
  return s->open(bytes, error) ? std::move(s) : nullptr;
}

}  // namespace ge::audio::detail
