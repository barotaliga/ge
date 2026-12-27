// THE LAB'S OWN INGEST: the server's side of a stream, enough of it to be sent one, so nothing here
// ever needs a real service. It answers the handshake and the commands as a service does, checks
// the key, and writes down every message it is sent: how many, when, which were keyframes, and
// the whole as an .flv that ffmpeg reads.
//
// One `LabIngest` is one connection, bytes in and bytes out; the `IngestRecord` it writes to
// outlives it, so a stream that comes back is one record. The rules make it a difficult server on
// request: a refusal that repeats the key, a list of codecs, a ping, a window.
//
// ge:summary The lab's own RTMP ingest: a service's side of a stream, recording what it is sent
// ge:keywords ingest rtmp server lab record flv publish refuse ping broadcast
// ge:skill replay labs
// ge:test tests/broadcast_stream_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "broadcast/amf0.hpp"
#include "broadcast/flv.hpp"
#include "broadcast/rtmp_chunks.hpp"
#include "broadcast/stream_key.hpp"

namespace ge::broadcast {

struct IngestRules {
  StreamKey key;                    // empty: any
  std::vector<std::string> codecs;  // the list told in `connect`'s answer; empty: none told
  bool refuse = false;              // `publish` refused, in a sentence that repeats the key
  uint32_t window = 0;              // > 0: asks to be acknowledged, and acknowledges, every so many
  bool ping = false;                // a ping once the stream runs
};

// What was sent, over every connection. `at_ms` is the ingest's clock when a message was whole.
struct IngestRecord {
  struct Picture {
    int64_t ms = 0;  // the packet's own time
    int64_t at_ms = 0;
    int connection = 0;
    bool key = false;
    size_t bytes = 0;
  };
  std::vector<Picture> pictures;
  int64_t sounds = 0;
  int64_t records = 0;  // codec records and metadata
  int connections = 0;  // that got as far as publishing
  int64_t pongs = 0;
  bool wrong_key = false;
  bool goodbye = false;
  FlvFile file;
};

class LabIngest {
 public:
  LabIngest(const IngestRules& rules, IngestRecord& record) : rules_(rules), record_(record) {}

  void put(std::span<const uint8_t> bytes, int64_t now_ms);
  void take(std::vector<uint8_t>& out);
  // It is done with the connection once what it said is sent.
  bool closing() const { return closing_; }

 private:
  void message(const RtmpMessage& m, int64_t now_ms);
  void command(const std::vector<Amf>& v, uint32_t stream);
  void say(const std::vector<Amf>& v, uint32_t stream);

  const IngestRules& rules_;
  IngestRecord& record_;
  std::vector<uint8_t> hello_;
  int said_hello_ = 0;  // 1: ours sent, 2: theirs whole
  std::vector<uint8_t> out_;
  RtmpChunkWriter writer_;
  RtmpChunkReader reader_{size_t{64} << 20};
  uint64_t received_ = 0, told_ = 0;
  bool live_ = false;
  bool closing_ = false;
};

}  // namespace ge::broadcast
