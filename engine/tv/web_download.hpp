// DOWNLOADING ONE WEB RECORDING (docs/tv.md § Recordings from the web). The span of bytes is
// requested and turned into the original file: used directly, inflated from a zip member with
// its CRC verified, or decoded by the game's callback for a game-specific bundle.
//
//   - Zip spans include 1 KiB of slack for the member header's variable part. Should that part be
//     larger, a second request fetches just the stored data, which is then appended to the header.
//   - When the id is a content hash from a hub, the finished bytes must hash to it.
//
// ge:summary Downloading one web recording by byte span and extracting it: plain, zip member, or
// ge:summary game bundle member; hub hashes verified
// ge:keywords tv web-recordings download span zip-member inflate crc bundle hash verify
// ge:skill net
// ge:test tests/tv_web_index_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "net/http_fetch.hpp"
#include "tv/web_source.hpp"

namespace ge::tv {

// The request in flight: where its range starts, and whether it is the zip member's second ask,
// which goes out alone when the first answer stopped short of the data.
struct DownloadLeg {
  int64_t range_start{0};
  bool data_only{false};
  std::vector<uint8_t> kept_head;  // the member's fixed 30 bytes, kept from the first answer
};

struct WebDownload {
  WebRecording rec;
  std::vector<uint8_t> bytes;  // the finished file, once `done`
  std::string error;
  bool done{false};
  bool running{false};
  DownloadLeg leg;
  net::HttpFetch http;
  net::HttpOptions http_options;

  // Starts the transfer of `what`, dropping whatever this download held before.
  void begin(const WebRecording& what, const net::HttpOptions& options, double now_s);
  // Moves the transfer on; true once it has ended, well or not (`error` says which).
  bool step(const RecordingKinds& kinds, double now_s);
};

// The recording's own bytes out of `piece`, which starts at `rec.from`: as they are, out of a zip
// member, or through the game's unpacker. Nothing, with `why`, when they cannot be had.
std::optional<std::vector<uint8_t>> extract_recording(const WebRecording& rec,
                                                      const RecordingKinds& kinds,
                                                      std::span<const uint8_t> piece,
                                                      std::string& why);

}  // namespace ge::tv
