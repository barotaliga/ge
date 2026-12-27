// A STREAM TO A SERVICE (docs/replays.md § Broadcasting to a video service): the capture's encoded
// packets sent as they come, kept in time with the link, taken up again when it drops.
//
// The packets wait in ONE QUEUE that the stream itself owns, whole and unencrypted, and go to the
// link only as it takes them. So the queue's age is the truth about the link (bitrate.hpp steps the
// pictures' rate by it), and when the link stops altogether there is something to drop:
//
// - NOTHING IS DROPPED while the queue is under `most_queue_ms`: a narrowed link makes the
//   pictures smaller, never fewer.
// - Past it, everything before the queue's last keyframe goes at once: a viewer sees a jump
//   to now, never a broken picture.
// - A LOST CONNECTION is made again after 1, 2, 4, 8, then every 15 s, for `give_up_ms`. While
//   there is none, the queue keeps only what follows its last keyframe, which is what the new
//   connection starts with, its clock at 0 again.
// - A service that says no at the first try is not asked again: the key or the settings are
//   wrong. One that says no after the stream ran is (it may still hold the old connection).
//
// `step` is the whole of it: no thread, no wall clock, any `Link`. live_stream.hpp runs it.
//
// ge:summary A stream to a video service: the send queue, the drops, the reconnects, the state
// ge:keywords stream broadcast send-queue drop keyframe reconnect backoff live state-machine
// ge:skill replay net
// ge:test tests/broadcast_stream_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "broadcast/bitrate.hpp"
#include "broadcast/flv.hpp"
#include "broadcast/link.hpp"
#include "broadcast/rtmp.hpp"
#include "broadcast/stream_key.hpp"
#include "capture/matroska.hpp"

namespace ge::broadcast {

struct StreamOptions {
  Ingest to;
  StreamKey key;
  capture::MatroskaOptions tracks;
  BitrateRange bitrate;
  int64_t most_queue_ms = 8000;
  int64_t give_up_ms = 120'000;
  // A stream without TLS sends the key in the clear: refused except to this machine itself.
  bool allow_plain = false;
};

enum class StreamState : uint8_t {
  kIdle,
  kConnecting,  // to the service, the first time or again
  kLive,
  kWaiting,  // the connection was lost; the next try is due
  kEnded,    // finished in order
  kFailed,   // refused, or given up: `why`
};

struct StreamStats {
  int64_t pictures = 0, sounds = 0;  // sent
  int64_t dropped_pictures = 0;      // given and never sent
  int64_t dropped_sounds = 0;
  uint64_t bytes = 0;  // the link's, every connection
  int64_t connections = 0;
  int64_t queue_ms = 0, queue_ms_max = 0;
  int64_t bitrate = 0;  // the pictures' now
  int64_t throughput = 0;
  int64_t downs = 0, ups = 0;
};

class Stream {
 public:
  using MakeLink = std::function<std::unique_ptr<Link>()>;

  bool open(StreamOptions o, MakeLink make, std::string& error);

  // The capture's packets, in time order; they wait their turn.
  void video(int64_t ms, bool key, std::span<const uint8_t> data);
  void audio(int64_t ms, std::span<const uint8_t> data);

  void step(int64_t now_ms);
  // No more packets come: what waits is sent (for up to 3 s), the stream ended with the service.
  void finish();

  StreamState state() const { return state_; }
  bool over() const { return state_ == StreamState::kEnded || state_ == StreamState::kFailed; }
  // What went wrong last, for the player; "" while nothing has.
  const std::string& why() const { return why_; }
  int64_t bitrate() const { return control_ ? control_->bitrate() : 0; }
  StreamStats stats() const;

 private:
  struct Item {
    uint8_t type = 0;
    bool key = false;
    int64_t ms = 0;
    int64_t came = 0;  // the stream's clock when it was given
    std::vector<uint8_t> message;
  };
  void add(Item item);
  void drop_before(size_t index);
  std::optional<size_t> last_key(size_t from) const;
  void connect();
  void lost(const std::string& why, bool refused);
  void start_sending();
  void feed();
  void end(StreamState s);

  StreamOptions opt_;
  MakeLink make_;
  FlvVideo video_ = FlvVideo::kNone;
  FlvAudio audio_ = FlvAudio::kNone;
  std::unique_ptr<BitrateControl> control_;
  std::unique_ptr<Link> link_;
  std::unique_ptr<RtmpClient> client_;
  std::deque<Item> queue_;
  std::vector<uint8_t> bytes_;  // scratch between the client and the link
  StreamState state_ = StreamState::kIdle;
  std::string why_;
  StreamStats stats_;
  uint64_t bytes_before_ = 0;  // the closed links'
  int64_t now_ = 0;
  int64_t since_ = 0;  // when this state began
  int64_t retry_at_ = 0, lost_at_ = INT64_MIN;
  int tries_ = 0;
  bool ever_live_ = false;
  bool started_ = false;  // this connection has had its first keyframe
  int64_t base_ms_ = 0;   // the packets' time this connection calls 0
  int64_t finishing_at_ = INT64_MIN, goodbye_at_ = 0;
  bool finishing_ = false, said_goodbye_ = false;
};

}  // namespace ge::broadcast
