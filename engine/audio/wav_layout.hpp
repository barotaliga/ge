// A WAV file's header read: where its samples are, how each is stored and where it loops. Under
// `read_wav` (pcm.hpp) and the sound file reader (sound_file.hpp); nothing else includes it.
//
// ge:summary A WAV's chunks settled: format, samples in place, the loop; one sample as a float
// ge:keywords wav riff layout find_wav sample-format 24-bit
// ge:skill audio
// ge:test tests/audio_pcm_test.cpp
#pragma once

#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>

namespace ge::audio {

struct WavLayout {
  enum class Kind : uint8_t { pcm8, pcm16, pcm24, pcm32, float32 };
  Kind kind = Kind::pcm16;
  int rate = 0, channels = 0;
  int width = 2;                  // bytes a sample
  int64_t frames = 0;             // a channel's
  const uint8_t* data = nullptr;  // in the file's own bytes
  int64_t loop_start = -1, loop_end = 0;

  // The `i`th sample (interleaved), -1..1.
  float sample(int64_t i) const {
    const uint8_t* s = data + i * width;
    switch (kind) {
      case Kind::pcm8:
        return static_cast<float>(static_cast<int>(s[0]) - 128) * (1.0f / 128);
      case Kind::pcm16:
        return static_cast<float>(static_cast<int16_t>(s[0] | (s[1] << 8))) * (1.0f / 32768);
      case Kind::pcm24:
        return static_cast<float>(whole(s, 3)) * (1.0f / 2147483648.0f);
      case Kind::pcm32:
        return static_cast<float>(whole(s, 4)) * (1.0f / 2147483648.0f);
      case Kind::float32:
        break;
    }
    const int32_t bits = whole(s, 4);
    float v;
    std::memcpy(&v, &bits, 4);
    return v != v ? 0 : v < -1 ? -1 : v > 1 ? 1 : v;
  }

 private:
  // A little-endian sample of `n` bytes at the top of 32 bits.
  static int32_t whole(const uint8_t* s, int n) {
    uint32_t v = 0;
    for (int k = 0; k < n; k++) v |= static_cast<uint32_t>(s[k]) << (8 * (4 - n + k));
    return static_cast<int32_t>(v);
  }
};

// The layout of the WAV in `bytes`; false with `*error` naming `where`, the fault and its byte.
bool find_wav(std::span<const uint8_t> bytes, std::string_view where, WavLayout* out,
              std::string* error);

}  // namespace ge::audio
