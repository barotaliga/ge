// THE METADATA BLOCK (docs/demo-metadata § 10.1): a demo's description of itself at the end of the
// file, in any demo format, found without knowing the format:
//
//   "DEMOMETA", the JSON or its zstd frame, then 24 bytes: its size (64 bits), its CRC-32 (32),
//   the block's version and whether it is inside a record of the format's own (16 each,
//   little-endian), "DEMOMEND"; then nothing, or a last record of at most 64 bytes
//
// What plays the demo gets the bytes before a bare block; one inside a record is the format's
// own to pass over, to replace and to take out. A `.ged` has no room for one, since its own
// index is last: it keeps the same bytes among its closing words (metadata_own.hpp).
//
// ge:summary The metadata block at the end of a demo of any format: find, read, write, take out
// ge:keywords demo-metadata metadata-block tail footer append embed foreign-format own-format crc32
// ge:keywords find_block take_block write_block without_block
// ge:skill replay
// ge:test tests/replay_metadata_block_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "replay/metadata.hpp"

namespace ge::replay::metadata {

inline constexpr uint32_t kBlockVersion = 1;
inline constexpr int64_t kBlockEnd = 88;  // the bytes at a file's end that tell of a block

struct BlockPlace {
  int64_t at = 0;    // where it begins: the demo's own bytes end there
  int64_t size = 0;  // of the packed description, which begins 8 bytes on
  uint32_t crc = 0, version = 0;
  bool bare = true;  // no part of a record, and the last thing in the file
};

// The block of a file of `size` bytes, off its last ones (`kBlockEnd` or more of them, or all).
// Whether it begins where it says is known only when `tail` reaches back to it; `take_block` looks.
std::optional<BlockPlace> find_block(std::span<const uint8_t> tail, int64_t size);

// The description in a file's block. `bytes` may be the file's end alone, from the byte `from` on.
// False with `why` empty: there is no block; else what is wrong with the one there.
bool take_block(std::span<const uint8_t> bytes, Demo& out, std::string& why, int64_t from = 0);

// The demo's own bytes: all of them when there is no block, or one inside a record. One this
// program cannot read is left out too.
std::span<const uint8_t> without_block(std::span<const uint8_t> file);

// `demo` written at the file's end, in place of the block it had. False with a line when that one
// is of a version this program does not know or inside a record, or `file` is a recording with a
// place of its own for it
// (`.ged`, `.geds`); `file` is then as it was. Whether the format's players allow it is the
// caller's to know (the standard, § 10.2).
bool write_block(std::vector<uint8_t>& file, const Demo& demo, std::string& error);

}  // namespace ge::replay::metadata
