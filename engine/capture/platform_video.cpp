// The platform's encoders' shared parts (platform_video.hpp): NV12 to and from I420, and the
// stubs a build without a platform encoder answers with. Each platform's encoder is its own file
// (videotoolbox.cpp, media_foundation.cpp, vaapi.cpp).
//
// ge:summary The platform encoders' shared checks, NV12, and the stubs for a build with none
// ge:keywords nv12 i420 stride chroma interleave stub no-platform-encoder
// ge:skill replay
// ge:test tests/capture_platform_video_test.cpp
#include "capture/platform_video.hpp"

#include <cmath>
#include <cstring>

#include "capture/yuv.hpp"

namespace ge::capture {

bool platform_options_ok(const PlatformVideoOptions& o, std::string& error) {
  error.clear();
  if (o.width > 0 && o.height > 0 && o.width % 2 == 0 && o.height % 2 == 0 && o.fps > 0)
    return true;
  error = "the platform encoder needs an even size and a frame rate over 0, not " +
          std::to_string(o.width) + "x" + std::to_string(o.height);
  return false;
}

int64_t default_bitrate(const PlatformVideoOptions& o) {
  return std::llround(0.1 * o.width * o.height * o.fps);
}

std::string platform_size_error(size_t bytes, int width, int height) {
  return "a picture of " + std::to_string(bytes) + " bytes, not the " +
         std::to_string(i420_bytes(width, height)) + " of I420 at the encoder's size";
}

bool platform_same_record(const std::vector<uint8_t>& track, const std::vector<uint8_t>& now,
                          int64_t ms, std::string& error) {
  if (now.empty() || now == track) return true;
  error = "the encoder's keyframe at " + std::to_string(ms) +
          " ms carries other parameter sets than the probe the file's track was opened with; the "
          "file cannot name two (skill: replay)";
  return false;
}

void i420_to_nv12(std::span<const uint8_t> i420, int width, int height, uint8_t* y, size_t y_stride,
                  uint8_t* uv, size_t uv_stride) {
  const auto w = static_cast<size_t>(width), h = static_cast<size_t>(height);
  const uint8_t* src = i420.data();
  for (size_t r = 0; r < h; r++) std::memcpy(y + r * y_stride, src + r * w, w);
  const uint8_t* u = src + w * h;
  const uint8_t* v = u + (w / 2) * (h / 2);
  for (size_t r = 0; r < h / 2; r++) {
    uint8_t* row = uv + r * uv_stride;
    for (size_t c = 0; c < w / 2; c++) {
      row[2 * c] = u[r * (w / 2) + c];
      row[2 * c + 1] = v[r * (w / 2) + c];
    }
  }
}

void nv12_to_i420(const uint8_t* y, size_t y_stride, const uint8_t* uv, size_t uv_stride, int width,
                  int height, std::vector<uint8_t>& i420) {
  const auto w = static_cast<size_t>(width), h = static_cast<size_t>(height);
  i420.resize(w * h * 3 / 2);
  for (size_t r = 0; r < h; r++) std::memcpy(i420.data() + r * w, y + r * y_stride, w);
  uint8_t* u = i420.data() + w * h;
  uint8_t* v = u + (w / 2) * (h / 2);
  for (size_t r = 0; r < h / 2; r++) {
    const uint8_t* row = uv + r * uv_stride;
    for (size_t c = 0; c < w / 2; c++) {
      u[r * (w / 2) + c] = row[2 * c];
      v[r * (w / 2) + c] = row[2 * c + 1];
    }
  }
}

#if !(GE_ENCODERS && (defined(__APPLE__) || defined(_WIN32))) && !GE_VAAPI

namespace {
constexpr const char* kNoPlatformEncoder =
    "this build has no platform video encoder (macOS, iOS, Windows and Linux have one, with "
    "GE_ENCODERS on); record with --codec=av1, or --codec=auto to fall back to it (skill: "
    "replay)";
}  // namespace

std::string_view platform_encoder_name(PlatformCodec) { return ""; }
std::string_view platform_decoder_name(PlatformCodec) { return ""; }

struct PlatformEncoder::Impl {};
PlatformEncoder::PlatformEncoder() = default;
PlatformEncoder::~PlatformEncoder() = default;
bool PlatformEncoder::open(PlatformCodec, const PlatformVideoOptions&, std::string& error) {
  error = kNoPlatformEncoder;
  return false;
}
bool PlatformEncoder::encode(std::span<const uint8_t>, int64_t, std::vector<Packet>&,
                             std::string& error) {
  error = kNoPlatformEncoder;
  return false;
}
bool PlatformEncoder::flush(std::vector<Packet>&, std::string&) { return true; }
bool PlatformEncoder::set_bitrate(int64_t) { return false; }

struct PlatformDecoder::Impl {};
PlatformDecoder::PlatformDecoder() = default;
PlatformDecoder::~PlatformDecoder() = default;
bool PlatformDecoder::open(PlatformCodec, std::span<const uint8_t>, int, int, std::string& error) {
  error = kNoPlatformEncoder;
  return false;
}
bool PlatformDecoder::decode(std::span<const uint8_t>, std::vector<uint8_t>&, int&, int&, bool& got,
                             std::string& error) {
  got = false;
  error = kNoPlatformEncoder;
  return false;
}

#endif

}  // namespace ge::capture
