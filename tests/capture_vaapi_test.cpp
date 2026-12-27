// Linux's platform encoder (engine/capture/vaapi.cpp) on the simulated graphics card
// (va_sim.hpp): every driver a player may have coding H.264 whose pictures decode bit for bit (by
// ffmpeg, a decoder that shares nothing with this code, where it is installed), a packet a
// picture at its time, a keyframe every two seconds, a new bitrate heard, every VA-API object let
// go; and the machine with no card, a card without a driver beside a good one, and a card that
// fails the first picture, where `auto` falls back to AV1.
//
// ge:summary Tests: VA-API's H.264 on a simulated card, decoded bit for bit; the fallbacks
// ge:keywords test vaapi va-sim simulated-driver h264 lossless ffmpeg fallback auto bitrate
// ge:skill replay testing
// ge:test tests/capture_vaapi_test.cpp
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "capture/annexb.hpp"
#include "capture/mux.hpp"
#include "capture/platform_video.hpp"
#include "capture/va_sim.hpp"
#include "capture/video.hpp"
#include "capture/yuv.hpp"
#include "check.hpp"

namespace gc = ge::capture;
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

namespace {

fs::path scratch() {
  const fs::path dir = fs::temp_directory_path() / "ge_capture_vaapi_test";
  fs::create_directories(dir);
  return dir;
}

bool have_ffmpeg() {
#ifdef _WIN32
  return false;
#else
  return std::system("ffmpeg -version > /dev/null 2>&1") == 0;
#endif
}

// A picture of every byte value, zeros and start codes among them, moved by `k`.
Bytes picture(int w, int h, int k) {
  Bytes f(gc::i420_bytes(w, h));
  uint32_t x = static_cast<uint32_t>(k) * 7919 + 1;
  for (size_t i = 0; i < f.size(); i++) {
    x = x * 1664525 + 1013904223;
    f[i] = i % 97 < 40 ? 0 : static_cast<uint8_t>(x >> 24);
    if (i % 97 == 40) f[i] = 1;
  }
  return f;
}

// `frames` pictures through `o`'s card into an .mp4, checked, and the file decoded by ffmpeg.
void coded_whole(const char* name, const gc::VaSimOptions& o, int w, int h) {
  constexpr int kFrames = 70, kFps = 30;
  const gc::VaSimulated card(o);
  if (!card.on) return;
  const std::string file = (scratch() / (std::string(name) + ".mp4")).string();
  Bytes raw;
  {
    gc::VideoEncoder enc;
    gc::VideoEncoderOptions v;
    v.width = w;
    v.height = h;
    v.fps = kFps;
    std::string error;
    CHECK_MSG(enc.open("auto", v, error), error.c_str());
    CHECK(enc.codec() == gc::VideoCodec::kH264 && enc.hardware());
    CHECK(enc.encoder() == "vaapi (hardware)");
    gc::MatroskaOptions m;
    gc::VideoTrack t;
    t.width = w;
    t.height = h;
    t.fps = kFps;
    t.codec = std::string(enc.matroska_codec());
    t.codec_private = enc.codec_private();
    m.video = t;
    gc::Mux mux;
    CHECK_MSG(mux.open(file, gc::Container::kMp4, m, error), error.c_str());
    std::vector<gc::Packet> packets;
    for (int k = 0; k < kFrames; k++) {
      const Bytes f = picture(w, h, k);
      raw.insert(raw.end(), f.begin(), f.end());
      const int64_t ms = k * 1000 / kFps;
      const size_t before = packets.size();
      CHECK_MSG(enc.encode(f, ms, packets, error), error.c_str());
      CHECK(packets.size() == before + 1);
      if (packets.size() != before + 1) return;
      CHECK(packets.back().ms == ms);
      CHECK(packets.back().key == (k == 0 || k == 60));
      CHECK(mux.video(ms, packets.back().key, packets.back().data, error));
      if (k == 10) CHECK(enc.set_bitrate(1'000'000) == o.rate_control);
    }
    CHECK(mux.close(kFrames * 1000 / kFps, error));
  }
  const gc::VaSimStats s = gc::va_sim_stats();
  CHECK(s.broken == 0 && s.alive == 0);
  CHECK(s.pictures == kFrames + 1 && s.keys == 3);  // the probe's, and one every two seconds
  // The rate told with each keyframe and once more when it changed.
  CHECK(s.rates == (o.rate_control ? 4 : 0));
  CHECK(s.bitrate == (o.rate_control ? 1'000'000 : 0));
  if (!have_ffmpeg()) return;
  const std::string out = (scratch() / (std::string(name) + ".yuv")).string();
  const std::string cmd = "ffmpeg -v error -xerror -y -i " + file +
                          " -f rawvideo -pix_fmt yuv420p -fps_mode passthrough " + out;
  CHECK(std::system(cmd.c_str()) == 0);
  std::ifstream in(out, std::ios::binary);
  const Bytes back{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  CHECK(back.size() == raw.size());
  CHECK(back == raw);
}

gc::VideoEncoderOptions small() {
  gc::VideoEncoderOptions v;
  v.width = 64;
  v.height = 48;
  return v;
}

}  // namespace

TEST(a_card_with_everything_codes_what_an_independent_decoder_gives_back_whole) {
  coded_whole("high", {}, 160, 96);
}

TEST(a_size_off_the_macroblocks_comes_back_at_its_own_size) { coded_whole("crop", {}, 150, 90); }

TEST(a_card_with_only_the_low_power_encoder_and_no_rate_control) {
  gc::VaSimOptions o;
  o.low_power = true;
  o.rate_control = false;
  coded_whole("low-power", o, 96, 64);
}

TEST(a_card_without_high_profile_is_given_the_plain_entropy_coder) {
  gc::VaSimOptions o;
  o.high = false;
  coded_whole("baseline", o, 96, 64);
}

TEST(a_driver_that_writes_its_own_headers) {
  gc::VaSimOptions o;
  o.packed = false;
  coded_whole("own-headers", o, 96, 64);
}

TEST(the_second_card_is_taken_when_the_first_has_no_driver) {
  gc::VaSimOptions o;
  o.cards = 2;
  coded_whole("two-cards", o, 96, 64);
}

TEST(no_card_or_one_that_fails_its_first_picture_falls_back_to_av1) {
  for (const int fail : {-1, 0}) {
    gc::VaSimOptions o;
    o.cards = fail < 0 ? 0 : 1;
    o.fail_at = fail;
    const gc::VaSimulated card(o);
    if (!card.on) return;
    std::string error;
    gc::VideoEncoder h264;
    CHECK(!h264.open("h264", small(), error));
    CHECK(error.find("no platform video encoder") != std::string::npos);
    CHECK(error.find("--codec=auto") != std::string::npos);
    CHECK(fail < 0 || error.find("simulated0") != std::string::npos);
    gc::VideoEncoder any;
    CHECK_MSG(any.open("auto", small(), error), error.c_str());
    CHECK(any.codec() == gc::VideoCodec::kAv1 && !any.hardware());
    CHECK(gc::va_sim_stats().alive == 0);
  }
}

TEST(a_card_that_fails_later_says_so_and_hevc_is_not_built) {
  gc::VaSimOptions o;
  o.fail_at = 2;
  const gc::VaSimulated card(o);
  if (!card.on) return;
  std::string error;
  gc::VideoEncoder e;
  CHECK(!e.open("hevc", small(), error));
  CHECK(error.find("--codec=h264") != std::string::npos);
  CHECK(e.open("h264", small(), error));
  std::vector<gc::Packet> packets;
  CHECK(e.encode(picture(64, 48, 0), 0, packets, error));
  CHECK(!e.encode(picture(64, 48, 1), 33, packets, error));
  CHECK(error.find("EndPicture") != std::string::npos);
  CHECK(!e.encode(Bytes(10), 66, packets, error));
}
