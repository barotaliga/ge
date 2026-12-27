// THE RTMP CLIENT, AS BYTES IN AND BYTES OUT (docs/replays.md § Broadcasting to a video service):
// the handshake, the commands that open a stream under the player's key, and the messages after it.
// It owns no socket and no clock, so a test plays a service at it byte by byte; stream.hpp carries
// its bytes over TLS.
//
//   hello    the handshake, both ways at once
//   asking   connect, then createStream and publish as the answers come
//   live     `send` is taken; pings answered, the server's windows acknowledged
//   ended    refused, or closed by the server: `why()` says it, with the key hidden
//
// The codecs that need Enhanced RTMP are named in `connect`; a server that answers with a list of
// what it takes and leaves ours out is refused here with a plain sentence, before a frame is sent.
//
// ge:summary The RTMP client without a socket: handshake, connect, publish, ping, acknowledge
// ge:keywords rtmp client handshake connect publish createstream onstatus enhanced-rtmp fourcclist
// ge:skill replay net
// ge:test tests/broadcast_rtmp_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "broadcast/amf0.hpp"
#include "broadcast/flv.hpp"
#include "broadcast/rtmp_chunks.hpp"
#include "broadcast/stream_key.hpp"

namespace ge::broadcast {

enum class RtmpState : uint8_t { kHello, kAsking, kLive, kEnded };

class RtmpClient {
 public:
  // The handshake's first bytes go to `out` at once.
  RtmpClient(const Ingest& to, const StreamKey& key, FlvVideo video, FlvAudio audio);

  // What the server sent.
  void put(std::span<const uint8_t> bytes);
  // What to send it, appended to `out`; the client keeps none of it.
  void take(std::vector<uint8_t>& out);

  RtmpState state() const { return state_; }
  // Why it ended, for the player, the key hidden.
  const std::string& why() const { return why_; }
  // The server said no: another try gets the same answer.
  bool refused() const { return refused_; }
  // The bytes the server says it has received.
  uint64_t acknowledged() const { return acknowledged_; }

  // A message of the stream (kRtmpVideo, kRtmpAudio, kRtmpData), live only.
  void send(uint8_t type, uint32_t ms, std::span<const uint8_t> data);
  // The stream ended in order.
  void finish();

 private:
  void hello();
  void message(const RtmpMessage& m);
  void command(const std::vector<Amf>& v);
  void call(const std::vector<Amf>& v, uint32_t stream);
  void end(const std::string& why, bool refused);
  bool takes_codecs(const Amf& info);

  Ingest to_;
  StreamKey key_;
  FlvVideo video_;
  FlvAudio audio_;
  RtmpState state_ = RtmpState::kHello;
  std::string why_;
  bool refused_ = false;
  std::vector<uint8_t> hello_;  // the server's handshake as it comes
  std::vector<uint8_t> out_;
  RtmpChunkWriter writer_;
  RtmpChunkReader reader_;
  uint32_t stream_ = 0;
  uint64_t received_ = 0, told_ = 0;
  uint32_t window_ = 0;
  uint64_t acknowledged_ = 0;
};

}  // namespace ge::broadcast
