// THE PLATFORM'S OWN VIDEO ENCODERS (docs/replays.md § The platform's encoders, M23d4): H.264
// and HEVC by the encoder the operating system ships, on its media engine when the machine has
// one, so a capture costs the game's frame almost nothing. Each platform is one file that alone
// includes its SDK; on a platform with none, a machine with no such encoder (or GE_ENCODERS off)
// every `open` answers so and the export falls back to the engine's own AV1 (capture/video.hpp's
// `auto`).
//
//   macOS, iOS    VideoToolbox (capture/videotoolbox.cpp): H.264 High and HEVC Main, the
//                 hardware encoder asked for and the system's software encoder taken without one
//   Windows       Media Foundation (capture/media_foundation.cpp): the graphics card's H.264 and
//                 HEVC encoders, then the system's software H.264
//   Linux         VA-API (capture/vaapi.cpp): the graphics card's H.264
//   later         MediaCodec on Android (M23d4)
//
// THE STREAM is what a muxer takes as is: every packet is one picture's NAL units, each led by its
// 4-byte length (the form Matroska's V_MPEG4/ISO/AVC and V_MPEGH/ISO/HEVC and MP4's avc1 and hvc1
// carry), with no B-frames (pictures come out in the order they went in, so decode order is
// presentation order and neither container needs a composition offset), a keyframe every
// `key_seconds`, at an average bitrate. `encode` waits for its picture's packet, so a packet comes
// out with its picture (a Windows driver that insists on a picture more gives it a call late). The
// track's codec private (the `avcC` or `hvcC` record) is known at open: a black picture is encoded
// once on a session of the same settings and its record kept; a keyframe later carrying another
// record is an error, since the file has already named one.
//
// THE DECODER is for the tests and the labs that read a file back; a player never needs it. Linux
// has none here (`platform_decoder_name`): its files are read back with ffmpeg.
//
// A SIMULATED GRAPHICS CARD (va_sim.hpp) stands in for Linux's in the tests and the labs.
//
// ge:summary The platform's H.264 and HEVC encoders (Apple's, Windows', Linux's), or stubs
// ge:keywords h264 hevc avc hvc avcc hvcc videotoolbox media-foundation vaapi hardware-encoder nal
// ge:keywords platform-encoder software-fallback bitrate keyframe no-b-frames decoder
// ge:skill replay
// ge:test tests/capture_platform_video_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "capture/annexb.hpp"
#include "capture/codecs.hpp"

namespace ge::capture {

// The platform's encoder's name for a codec ("videotoolbox", "media-foundation", "vaapi"), or ""
// when this build or this machine has none.
std::string_view platform_encoder_name(PlatformCodec c = PlatformCodec::kH264);
// The platform's decoder's name for a codec, or "".
std::string_view platform_decoder_name(PlatformCodec c = PlatformCodec::kH264);

struct PlatformVideoOptions {
  int width = 0, height = 0;  // both even
  double fps = 30;
  int64_t bitrate = 0;  // bits a second; 0: 0.1 bit a pixel a frame (2.8 Mbit/s at 720p30)
  double key_seconds = 2;
  // Over 0 (up to 1): a constant quality in place of the bitrate, for a still (capture/still.hpp).
  double quality = 0;
};

class PlatformEncoder {
 public:
  PlatformEncoder();
  ~PlatformEncoder();
  PlatformEncoder(const PlatformEncoder&) = delete;
  PlatformEncoder& operator=(const PlatformEncoder&) = delete;

  bool open(PlatformCodec c, const PlatformVideoOptions& o, std::string& error);
  // One I420 picture (the open size) shown at `ms`; its packet is appended to `out`.
  bool encode(std::span<const uint8_t> i420, int64_t ms, std::vector<Packet>& out,
              std::string& error);
  bool flush(std::vector<Packet>& out, std::string& error);
  // A new average bitrate from the next picture on (a stream over a narrowing link); false when
  // this encoder holds none (a constant quality, a driver without rate control).
  bool set_bitrate(int64_t bits_per_second);
  // The `avcC` or `hvcC` record (empty before open).
  const std::vector<uint8_t>& codec_private() const { return config_; }
  // Whether the pictures go through the machine's media engine rather than the processor.
  bool hardware() const { return hardware_; }

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
  std::vector<uint8_t> config_;
  bool hardware_ = false;
};

class PlatformDecoder {
 public:
  PlatformDecoder();
  ~PlatformDecoder();
  PlatformDecoder(const PlatformDecoder&) = delete;
  PlatformDecoder& operator=(const PlatformDecoder&) = delete;

  // A track of `c` with its codec private `config` at `width` x `height`.
  bool open(PlatformCodec c, std::span<const uint8_t> config, int width, int height,
            std::string& error);
  // One packet; the next picture decoded replaces `i420` and sets `width` and `height`, and `got`
  // says whether one was ready. Pictures come in the packets' order, but a system's decoder may
  // give one a call late: after the last packet, an empty one asks for what is left until `got`
  // is false.
  bool decode(std::span<const uint8_t> packet, std::vector<uint8_t>& i420, int& width, int& height,
              bool& got, std::string& error);

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
};

// What every platform's file asks and answers alike: the options checked, the default bitrate, a
// picture of the wrong size, and a keyframe naming other parameter sets than the track's record
// (true when `now` is empty or the same).
bool platform_options_ok(const PlatformVideoOptions& o, std::string& error);
int64_t default_bitrate(const PlatformVideoOptions& o);
std::string platform_size_error(size_t bytes, int width, int height);
bool platform_same_record(const std::vector<uint8_t>& track, const std::vector<uint8_t>& now,
                          int64_t ms, std::string& error);

// NV12 (the luma plane, then one plane of interleaved chroma) to I420 and back, row by row with
// each plane's own stride: the layout the platforms' encoders take and their decoders give.
void i420_to_nv12(std::span<const uint8_t> i420, int width, int height, uint8_t* y, size_t y_stride,
                  uint8_t* uv, size_t uv_stride);
void nv12_to_i420(const uint8_t* y, size_t y_stride, const uint8_t* uv, size_t uv_stride, int width,
                  int height, std::vector<uint8_t>& i420);

}  // namespace ge::capture
