// THE STREAM A GAME STARTS (docs/replays.md § Broadcasting to a video service): the sink a live
// capture hands its packets to (capture/packet_sink.hpp), the stream (stream.hpp) and the thread it
// runs on. The capture's worker leaves a packet under a lock and goes on; the looking up of names,
// the socket, TLS and the retries are all on this thread, so neither the game nor the encoder ever
// waits for the network.
//
//   LiveStream stream(options);                  // the address, the key, the bitrate
//   capture::LiveOptions o;  o.sink = &stream;   // and o.file, to keep a copy as well
//   live.open(o, now, error);                    // the capture tells the stream its codecs
//   stream.status()                              // for the game's own light: state, why, numbers
//   live.close(error);  stream.close();          // what waits is sent, for up to 3 s
//
// `sound_for` picks the sound's codec: AAC wherever the system has an encoder, since every service
// takes it, else Opus for a server that takes that; a service known to take AAC alone is
// refused before anything is opened.
//
// ge:summary The live stream: a capture's packets sent to a service on a thread of their own
// ge:keywords live-stream broadcast sink thread status aac opus service
// ge:skill replay net
// ge:test tests/broadcast_live_test.cpp
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "broadcast/stream.hpp"
#include "capture/packet_sink.hpp"
#include "net/tls_stream.hpp"

namespace ge::broadcast {

struct LiveStreamOptions {
  Ingest to;
  StreamKey key;
  int64_t bitrate = 6'000'000;  // the pictures' at most
  int64_t sound_bitrate = 160'000;
  bool allow_plain = false;
  net::TlsOptions trust;  // the system's roots
};

struct LiveStatus {
  StreamState state = StreamState::kIdle;
  std::string why;  // what went wrong last, the key hidden
  StreamStats stats;
};

class LiveStream final : public capture::PacketSink {
 public:
  explicit LiveStream(LiveStreamOptions o) : opt_(std::move(o)), bitrate_(opt_.bitrate) {}
  ~LiveStream() override { close(); }

  bool begin(const capture::MatroskaOptions& tracks, std::string& error) override;
  void video(int64_t ms, bool key, std::span<const uint8_t> data) override;
  void audio(int64_t ms, std::span<const uint8_t> data) override;
  int64_t bitrate() const override { return bitrate_.load(std::memory_order_relaxed); }

  LiveStatus status() const;
  // No more packets: what waits is sent and the service told; blocks for up to 3 s.
  void close();

 private:
  struct Given {
    bool picture = false, key = false;
    int64_t ms = 0;
    std::vector<uint8_t> data;
  };
  void give(Given g);
  void work();

  LiveStreamOptions opt_;
  std::atomic<int64_t> bitrate_;
  mutable std::mutex mu_;
  std::condition_variable wake_;
  std::vector<Given> given_;
  LiveStatus status_;
  bool closing_ = false, over_ = false;
  Stream stream_;  // the thread's own once it runs
  std::thread thread_;
};

// The sound's codec for a stream ("aac" or "opus"); "" with `error` when `aac_only` asks for what
// this system cannot make.
std::string sound_for(bool aac_only, std::string& error);

}  // namespace ge::broadcast
