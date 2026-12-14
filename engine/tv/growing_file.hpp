// LIVE TV FROM A GAME THAT IS STILL RECORDING (docs/tv.md § A recording that grows). A game that
// writes its own recording format can put a match on TV while it is being played: its bytes are
// wrapped, as they arrive, in the engine's replay file, one second per block, so a node can hand
// the file on at once and anyone who unwraps it, mid-match or after, gets the game's bytes exactly.
//
// The game's part is three things: what it is called, its bytes, and its clock in milliseconds.
//
//   - A broadcast opens with the replay file's header. Its meta marks the payload as raw game bytes
//     whose size is still unknown (a "bytes" of 0) with no keyframe stride; anything the caller
//     adds follows. The one track is 2, "recording", compressed messages: where a match already
//     over is packed too, so a reader needs no second path.
//   - Bytes wait in the current second until a clock reading shows the second is up; then they go
//     out as one message stamped at that second's beginning. The recording's frames build on each
//     other, so a reader can only enter at block zero: that is the sole keyframe, and a latecomer
//     replays the match from its first second.
//   - Closing flushes what is waiting and writes the trailer: the length in milliseconds, the count
//     of game bytes, and the caller's extra fields. Further bytes or readings change nothing.
//   - `fresh` gives a node the part of the file it has not been given, so it sees every byte once.
//
// The file keeps writing into its own buffer, so the object stays where it was made.
//
// ge:summary Live TV from a game still recording: its bytes wrapped a second per block in the
// ge:summary engine's replay file, handed on to a node as they come, closed with a trailer
// ge:keywords tv growing-file live recording broadcast replay-file block second track zstd fresh
// ge:keywords bytes keyframe late-viewer duration trailer
// ge:skill replay net
// ge:test tests/tv_growing_file_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "replay/stream.hpp"

namespace ge::tv {

inline constexpr uint32_t kRawStreamTrack = 2;
inline constexpr int64_t kGrowingBlockMs = 1000;

class GrowingFile {
 public:
  GrowingFile() = default;
  GrowingFile(const GrowingFile&) = delete;
  GrowingFile& operator=(const GrowingFile&) = delete;
  GrowingFile(GrowingFile&&) = delete;
  GrowingFile& operator=(GrowingFile&&) = delete;
  ~GrowingFile() = default;

  // Everything forgotten and the header written for `game`, `extra` after the file's own meta.
  void start(std::string_view game, const replay::Meta& extra = {});
  void append(std::span<const uint8_t> bytes);
  void clock(int64_t now_ms);
  void finish(const replay::Meta& extra = {});
  // Whatever the file gained since a node last asked.
  std::span<const uint8_t> fresh();

  bool ended() const { return ended_; }
  int64_t blocks() const { return blocks_; }
  int64_t recording_bytes() const { return total_; }
  int64_t elapsed_ms() const { return elapsed_ms_; }
  const std::vector<uint8_t>& output() const { return out_; }

 private:
  void seal_second();

  std::vector<uint8_t> out_;
  replay::StreamWriter writer_;
  std::vector<uint8_t> second_;  // this second's bytes, not yet in a block
  size_t handed_{0};
  std::optional<int64_t> origin_ms_;
  int64_t block_from_ms_{0};
  int64_t elapsed_ms_{0};
  int64_t blocks_{0};
  int64_t total_{0};
  bool ended_{false};
};

}  // namespace ge::tv
