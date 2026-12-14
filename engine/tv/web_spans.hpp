// BYTE SPANS OF A WEB FILE (docs/tv.md § Recordings from the web): asking for part of a file over
// HTTP and cutting the wanted part out of whatever came back, and a zip read through its tail and
// its member table alone, so that a big archive is never fetched whole to list it.
//
// ge:summary Byte spans of a web file: the range asked for, the slice taken, a zip's tail and its
// ge:summary member table read into recordings
// ge:keywords tv web-recordings span range zip-trailer member-table slice
// ge:skill net
// ge:test tests/tv_web_index_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "net/http_fetch.hpp"
#include "tv/web_index.hpp"
#include "tv/web_source.hpp"

namespace ge::tv {

// The part of a response body starting at file offset `from`, whether the server returned a span
// or the entire file; empty if the body does not cover that offset.
std::span<const uint8_t> range_slice(const net::HttpFetch& f, int64_t from);
// Request options for an inclusive span, with the body limit raised to at least 64 MiB.
net::HttpOptions range_options(const net::HttpOptions& base, int64_t from, int64_t to);

// Where a zip's member table sits, and how many members it lists, as its end record says.
struct ZipTail {
  uint64_t dir_at{0}, dir_bytes{0};
  uint32_t count{0};
};

// The end record found in the last bytes of an archive of `archive_bytes`; nothing when there is
// none, or when the table it names would run past the archive's end.
std::optional<ZipTail> locate_zip_end(std::span<const uint8_t> tail, uint64_t archive_bytes);

// Walks `count` entries of the archive's central listing and adds each one whose ending the game
// plays to `l`; false with `why` naming the entry where the listing breaks.
bool parse_zip_members(WebIndex& l, const RecordingKinds& kinds, const IndexedBundle& bundle,
                       std::span<const uint8_t> dir, uint32_t count, std::string& why);

}  // namespace ge::tv
