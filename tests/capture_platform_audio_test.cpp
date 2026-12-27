// The platform's AAC encoder where there is one: a tone in, packets of 1024 samples out in time
// order from 0, near the bitrate asked, and refused with a sentence where there is none.
//
// ge:summary The system's AAC encoder: packets, times, bitrate; a clear refusal on Linux
// ge:keywords aac platform-audio audiotoolbox media-foundation packets test
// ge:skill replay testing
#include <cstdio>
#include <string>
#include <vector>

#include "capture/platform_audio.hpp"
#include "check.hpp"

namespace gc = ge::capture;

TEST(capture_platform_aac_codes_a_tone) {
  gc::PlatformAac aac;
  std::string error;
  if (gc::platform_aac_name().empty()) {
    CHECK(!aac.open(160'000, error) && error.find("Opus") != std::string::npos);
    std::printf("skipped: this system has no AAC encoder\n");
    return;
  }
  CHECK_MSG(aac.open(160'000, error), error);
  std::vector<float> two_seconds(192'000);
  for (size_t i = 0; i < two_seconds.size(); i++) {
    two_seconds[i] = (i / 2 % 109 < 54 ? 0.25f : -0.25f) + (i / 2 % 13 < 6 ? 0.05f : -0.05f);
  }
  std::vector<gc::Packet> out;
  // In pulls that are no whole number of packets.
  for (size_t at = 0; at < 96'000; at += 480) {
    CHECK_MSG(aac.push(&two_seconds[2 * at], 480, out, error), error);
  }
  CHECK_MSG(aac.finish(out, error), error);
  const int64_t whole = static_cast<int64_t>(out.size()) * gc::kAacPacketSamples - aac.delay();
  CHECK(whole >= 96'000 && whole < 96'000 + 4 * gc::kAacPacketSamples);
  size_t bytes = 0;
  for (size_t i = 0; i < out.size(); i++) {
    CHECK(!out[i].data.empty());
    if (i > 0) CHECK(out[i].ms >= out[i - 1].ms);
    bytes += out[i].data.size();
  }
  CHECK(!out.empty() && out[0].ms == 0 && out.back().ms < 2100);
  CHECK(bytes * 8 / 2 > 60'000 && bytes * 8 / 2 < 260'000);
}
