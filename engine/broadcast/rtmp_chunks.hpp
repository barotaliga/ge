// RTMP'S CHUNKS: how its messages share one connection. A message (a command, a picture, a packet
// of sound) is cut into chunks of at most the agreed size, each behind a header that says which of
// the "chunk streams" it belongs to; the reader puts them together again. Both ends of a stream use
// the same two pieces, so the lab's ingest reads what the client writes by the same rules a service
// does.
//
// The writer sends every message with a full header (type 0) and its later chunks with the shortest
// one (type 3): the compressed headers between save 8 bytes a message, of the 20 000 a picture has.
// The reader takes every form, since a service sends what it likes.
//
// ge:summary RTMP messages cut into chunks and put together again
// ge:keywords rtmp chunk chunk-stream message header extended-timestamp set-chunk-size wire
// ge:skill replay net
// ge:test tests/broadcast_rtmp_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace ge::broadcast {

// The message types used.
enum RtmpType : uint8_t {
  kRtmpChunkSize = 1,
  kRtmpAbort = 2,
  kRtmpAck = 3,
  kRtmpControl = 4,
  kRtmpWindow = 5,
  kRtmpBandwidth = 6,
  kRtmpAudio = 8,
  kRtmpVideo = 9,
  kRtmpData = 18,
  kRtmpCommand = 20,
};

struct RtmpMessage {
  uint8_t type = 0;
  uint32_t stream = 0;
  uint32_t ms = 0;
  std::vector<uint8_t> data;
};

class RtmpChunkWriter {
 public:
  // The most a chunk carries from here on: written to the other end first.
  void set_chunk_size(uint32_t size, std::vector<uint8_t>& out);
  void write(uint8_t type, uint32_t stream, uint32_t ms, std::span<const uint8_t> data,
             std::vector<uint8_t>& out) const;

 private:
  uint32_t chunk_ = 128;
};

class RtmpChunkReader {
 public:
  // `most`: the largest message taken; a longer one fails the reader.
  explicit RtmpChunkReader(size_t most = size_t{8} << 20) : most_(most) {}
  void put(std::span<const uint8_t> bytes);
  // The next whole message; false when none is whole yet or the bytes are no RTMP (`broken`).
  // The other end's chunk size and aborts are taken here and not returned.
  bool next(RtmpMessage& out);
  bool broken() const { return broken_; }

 private:
  struct Channel {
    uint32_t ms = 0, delta = 0, length = 0, stream = 0;
    uint8_t type = 0;
    bool extended = false, started = false;
    std::vector<uint8_t> data;
  };
  bool chunk(bool& whole, RtmpMessage& out);

  std::map<uint32_t, Channel> channels_;
  std::vector<uint8_t> in_;
  size_t at_ = 0;
  uint32_t chunk_ = 128;
  size_t most_;
  bool broken_ = false;
};

// Big-endian numbers, RTMP's own.
void put_be(std::vector<uint8_t>& out, uint64_t v, int bytes);
uint32_t get_be(std::span<const uint8_t> in, size_t at, int bytes);

}  // namespace ge::broadcast
