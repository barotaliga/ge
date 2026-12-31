// A RECORDING WATCHED IN A TEST, a frame at a time, with its action replays: the driver every
// classic game's replay test plays its short match with (docs/porting/demos.md § Action replays
// and autotrack).
//
// ge:summary Test helper: a recording's bytes played by the window's playback, replays on
// ge:keywords test helper action-replay watched playback demo_replays per-game
// ge:skill shooter replay testing
// ge:test tests/shooters_edge_demo_replays_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"

namespace replay_watch {

namespace cl = shooters_edge::client;
namespace gr = ge::replay;

inline constexpr double kFrame = 0.05;

inline bool of_kind(const gr::Highlight& h, const std::string& kind) {
  return std::find(h.kinds.begin(), h.kinds.end(), kind) != h.kinds.end();
}

inline cl::Timedemo opened(const std::vector<uint8_t>& bytes) {
  cl::Timedemo t;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, t.demo, error), error.c_str());
  t.start = t.demo;
  t.active = t.paced = true;
  return t;
}

struct Watched {
  cl::DemoPlayback p;
  cl::Timedemo t;
  std::string error;
  std::vector<std::string> said;
  double now = 0;
  bool ended = false;
  std::array<bool, 64> keys{};  // pressed at the next step

  // `track`: the player watched (-1: the recording's own).
  explicit Watched(const std::vector<uint8_t>& bytes, int track) : t(opened(bytes)) {
    CHECK(cl::playback_begin(p, t, error));
    p.replays.watched = true;
    p.replays.view.settings.rest_s = 10;  // a test's match is short
    t.demo.track = track;
  }
  void step() {
    now += kFrame;
    const cl::TimedemoStep got =
        cl::playback_step(p, t, {keys, -1, -1, false}, 1280, 720, kFrame, now, said, error);
    ended = ended || got == cl::TimedemoStep::end || got == cl::TimedemoStep::error;
    keys.fill(false);
  }
  bool on() const { return cl::replay_on(p.replays); }
  const gr::Highlight& moment() const { return p.replays.view.on; }
  // Until a replay begins; false when the recording ends first.
  bool to_replay() {
    while (!on() && !ended && now < 300) step();
    return on();
  }
};

}  // namespace replay_watch
