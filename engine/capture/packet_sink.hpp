// WHERE ENCODED PACKETS GO BESIDES A FILE: a live capture hands every packet it writes to its sink
// too, in the same order, so a stream to a service (engine/broadcast) is the capture with another
// end, with or without a file. The sink also says how large the pictures may be from here on:
// the capture asks it before each one, on its own worker.
//
// ge:summary The seam a live capture's encoded packets leave by: tracks, packets, the bitrate asked
// ge:keywords packet-sink sink live-capture stream encoded packets bitrate seam
// ge:skill replay
// ge:test tests/broadcast_live_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "capture/matroska.hpp"

namespace ge::capture {

class PacketSink {
 public:
  PacketSink() = default;
  PacketSink(const PacketSink&) = delete;
  PacketSink& operator=(const PacketSink&) = delete;
  virtual ~PacketSink() = default;

  // The tracks that come, their codecs' records with them; false refuses the capture.
  virtual bool begin(const MatroskaOptions& tracks, std::string& error) = 0;
  // None of these may wait: they are called on the capture's worker.
  virtual void video(int64_t ms, bool key, std::span<const uint8_t> data) = 0;
  virtual void audio(int64_t ms, std::span<const uint8_t> data) = 0;
  // The pictures' bitrate from here on, bits a second; 0 leaves the encoder's own way.
  virtual int64_t bitrate() const = 0;
};

}  // namespace ge::capture
