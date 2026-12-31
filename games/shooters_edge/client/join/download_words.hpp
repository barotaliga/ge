// A DOWNLOAD IN WORDS: what a joining screen says of the file coming down (JoinShown), for the
// games whose screens word it alike; each places the words itself.
//
//   const DownloadWords w = download_words(shown);   // shown.file is not empty
//
// - `file`: the name with its share, `maps.pk3 (40%)`; the name alone while the size is untold.
// - `left`: `estimating` until 4 KB came over a whole second (and while the size is untold), then
//   the time left.
// - `copied`: `(400 KB of 1.20 MB copied)`, without `of` while the size is untold.
// - `rate`: `25 KB/Sec`; "" until 4 KB came over a whole second.
//
// The rate and the time left go by what came since the download started: bytes kept from one cut
// short (`JoinShown::held`) count in the share and the bytes come only.
//
// Sizes are told in whole bytes and KB, and in MB and GB with two decimals, each unit from just
// above the one before (1024 bytes are still `1024 bytes`).
//
// ge:summary A joined server's file coming down, told in words: share, time left, bytes, rate
// ge:keywords download download-progress download_words readable_size time_left_words copied
// ge:keywords estimated-time-left transfer-rate estimating joining-screen
// ge:skill ui net
// ge:test tests/shooters_edge_download_words_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooters_edge/client/join/join_shown.hpp"

namespace shooters_edge::client {

// A byte count: `512 bytes`, `400 KB`, `1.20 MB`, `2.05 GB`.
std::string readable_size(int64_t bytes);
// Whole seconds: `42 sec`, `3 min 5 sec`, `2 hr 10 min`.
std::string time_left_words(int64_t seconds);

struct DownloadWords {
  std::string file, left, copied, rate;
};
DownloadWords download_words(const JoinShown& shown);

}  // namespace shooters_edge::client
