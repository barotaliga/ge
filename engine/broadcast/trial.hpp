// A STREAM ON TRIAL: a pretend camera, a pretend line whose width follows a schedule, and the lab's
// ingest at its far end, all on one clock. Nothing is encoded and nothing is on a network, so a
// minute of streaming takes a few milliseconds and gives the same answer to the bit everywhere;
// the lab `stream` and the tests read from it whether every picture came, how late, and how the
// bitrate moved.
//
// The camera makes a keyframe every two seconds (six pictures' worth of bytes) and the pictures
// between, their sizes scattered by a seeded generator round what the bitrate it is asked for
// gives, taking up a new bitrate at its next picture as a real encoder does. The line has a
// buffer of its own, as a system's socket has, so some of what is sent is already out of reach.
//
// ge:summary A stream over a pretend line that narrows and breaks, deterministic, for lab and tests
// ge:keywords trial simulated link narrow bandwidth schedule outage broadcast deterministic
// ge:skill replay labs
// ge:test tests/broadcast_stream_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "broadcast/ingest.hpp"
#include "broadcast/stream.hpp"

namespace ge::broadcast {

// From `from_ms` the line carries `rate` bits a second; 0: it is cut, and an attempt to connect
// fails.
struct LineChange {
  int64_t from_ms = 0;
  int64_t rate = 0;
};

struct TrialOptions {
  int64_t seconds = 60;
  double fps = 60;
  int64_t bitrate = 6'000'000;
  std::vector<LineChange> line{{0, 20'000'000}};
  int64_t delay_ms = 20;                   // one way
  size_t line_buffer = size_t{64} * 1024;  // what the line holds before it takes no more
  uint32_t seed = 1;
  bool steady = false;  // the bitrate never moves: what the control is measured against
  IngestRules rules;
  StreamKey key{"trial-key-0000-not-a-real-one"};
};

struct TrialRow {  // once a second
  int64_t ms = 0;
  int64_t line = 0;        // bits a second the line has
  int64_t bitrate = 0;     // asked of the camera
  int64_t throughput = 0;  // carried
  int64_t queue_ms = 0;
  StreamState state = StreamState::kIdle;
};

struct TrialResult {
  std::vector<TrialRow> rows;
  StreamStats stats;
  StreamState state = StreamState::kIdle;
  std::string why;
  IngestRecord record;
  int64_t given = 0;        // pictures the camera made
  int64_t late_ms_max = 0;  // the longest from a picture's making to its arrival
  int64_t late_ms_end = 0;  // over the last second
  bool in_order = true;     // every connection's pictures in time order from a keyframe
};

TrialResult run_trial(const TrialOptions& o);

}  // namespace ge::broadcast
