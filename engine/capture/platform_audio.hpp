// THE PLATFORM'S OWN AAC ENCODER, for a stream to a service that takes no other sound
// (docs/replays.md § Broadcasting to a video service). As with H.264 and HEVC (platform_video.hpp),
// AAC is only ever made by the operating system: AudioToolbox on macOS and iOS, Media Foundation on
// Windows. Linux has none, so `platform_aac_name` is "" there and a stream offers Opus.
//
// 48 kHz stereo in, AAC-LC out in packets of 1024 samples, each stamped with the time its first
// sample is heard: the encoder's own delay is taken off, and a packet that would come before 0 is
// stamped 0.
//
// ge:summary AAC-LC by the system's encoder: AudioToolbox, Media Foundation, none on Linux
// ge:keywords aac aac-lc audiotoolbox media-foundation platform audio encoder stream
// ge:skill replay
// ge:test tests/capture_platform_audio_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "capture/codecs.hpp"

namespace ge::capture {

inline constexpr int kAacPacketSamples = 1024;

// Who encodes it: "audiotoolbox", "media-foundation", or "" where the system has no encoder.
std::string_view platform_aac_name();

class PlatformAac {
 public:
  PlatformAac();
  ~PlatformAac();
  PlatformAac(const PlatformAac&) = delete;
  PlatformAac& operator=(const PlatformAac&) = delete;

  bool open(int bitrate, std::string& error);
  // `frames` interleaved stereo frames at 48 kHz; every packet they complete goes to `out`.
  bool push(const float* stereo, size_t frames, std::vector<Packet>& out, std::string& error);
  // Silence until every sample pushed is in a packet.
  bool finish(std::vector<Packet>& out, std::string& error);
  // The time the next packet will be stamped with.
  int64_t next_ms() const;
  int delay() const { return delay_; }  // the encoder's, in samples
  // The AudioSpecificConfig: AAC-LC, 48 kHz, stereo.
  std::vector<uint8_t> codec_private() const { return {0x11, 0x90}; }

 private:
  // One packet's worth of samples through the encoder; what it gives, stamped, into `out`.
  bool encode(const float* stereo, std::vector<Packet>& out, std::string& error);
  void give(std::vector<uint8_t> data, std::vector<Packet>& out);

  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::vector<float> held_;  // pushed, not yet a packet's worth
  int64_t pushed_ = 0;       // samples
  int64_t packets_ = 0;
  int delay_ = 0;
};

}  // namespace ge::capture
