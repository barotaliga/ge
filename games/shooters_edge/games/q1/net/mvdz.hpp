// THE MVDZ FORMAT (`.mvdz`, version 1): a multiview recording kept in about a fifth of its size
// and given back byte for byte. A general packer sees bytes; this one reads the recording command
// by command and codes each number by what the same player, entity or stat said last, so it packs
// two to three times smaller than zstd does.
//
//   "MVDZ", u32 version
//   segments: u32 stored size, u32 plain size, u32 demo ms, u32 CRC-32 of the plain bytes, bytes
//   trailer:  u32 0, u32 CRC-32 of the whole recording, SHA-256 of it
//
// A segment is whole records of at most 256 KiB, coded with nothing carried over from the one
// before, so segments are packed and unpacked side by side; one whose bytes do not shrink is kept
// as they are. The packer has no settings: a recording has exactly one packed form.
//
// - `mvdz_unpack` checks every sum the format says to, and refuses a damaged file or another
//   version in words. The segment's duration and the trailer's SHA-256 are what the packer
//   claimed: `mvdz_info` reads them without unpacking.
// - `mvdz_pack` takes any bytes (what does not read as a recording is stored) and unpacks what it
//   wrote before handing it back.
//
// The walk over a recording's records is mvdz_walk.hpp's, the coder under it mvdz_coder.hpp's.
//
// ge:summary The MVDZ format: a multiview recording packed by its own fields and given back exactly
// ge:keywords mvdz mvd packed-demo compression multiview segment crc32 sha256 lossless
// ge:keywords is_mvdz mvdz_pack mvdz_unpack mvdz_info
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_mvdz_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace shooters_edge::net {

inline constexpr uint32_t kMvdzVersion = 1;
inline constexpr size_t kMvdzSegment = size_t{1} << 18;  // a segment's plain bytes at most
// The largest recording unpacked: a small damaged file must not ask for all the memory there is.
inline constexpr uint64_t kMvdzMost = uint64_t{1} << 30;

// Whether `bytes` open as an MVDZ file, of any version.
bool is_mvdz(std::span<const uint8_t> bytes);

struct MvdzInfo {
  uint64_t size = 0;         // the recording's bytes
  uint64_t duration_ms = 0;  // its length by its own clock
  size_t segments = 0;
  uint32_t crc32 = 0;
  std::array<uint8_t, 32> sha256{};
};

// What the file says of its recording, read off the segments' heads; false with the reason. Its
// length and SHA-256 are the packer's word: unpacking checks only the CRC-32.
bool mvdz_info(std::span<const uint8_t> file, MvdzInfo& out, std::string& error);
// The recording; false with the reason, `out` then empty.
bool mvdz_unpack(std::span<const uint8_t> file, std::vector<uint8_t>& out, std::string& error);
// `recording` packed; false when what was written did not unpack to the same bytes.
bool mvdz_pack(std::span<const uint8_t> recording, std::vector<uint8_t>& out, std::string& error);

}  // namespace shooters_edge::net
