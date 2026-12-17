// A match a Quake III Arena server kept, played one eye at a time (q3_demo_play.hpp § A MATCH A
// SERVER KEPT): the file unwrapped into the eye of the lowest player, and the eye changed to
// another player's at the frame the reader stands at.
//
// ge:summary Quake III Arena: a server's replay file opened as one player's eye, and followed
// ge:keywords q3 demo ged replay-file eye pov follow demo_unwrap demo_follow demo_track eyes_source
// ge:keywords live-eye q3_live_eye_open
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#include <memory>
#include <utility>

#include "replay/stream.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"

namespace shooters_edge::client {

namespace {
Q3ReplayEye g_make = nullptr;
Q3LiveEyeMake g_live = nullptr;
}  // namespace

void q3_set_replay_eye(Q3ReplayEye make) { g_make = make; }
Q3ReplayEye q3_replay_eye() { return g_make; }
void q3_set_live_eye(Q3LiveEyeMake make) { g_live = make; }
std::unique_ptr<LiveEye> q3_live_eye_open(std::span<const uint8_t> stream) {
  return g_live != nullptr ? g_live(stream) : nullptr;
}

int q3_demo_unwrap(std::vector<uint8_t>& bytes, Demo& out, std::string& error) {
  if (g_make == nullptr || !ge::replay::is_stream(bytes)) return 0;
  std::vector<uint8_t> eye;
  const int made = g_make(bytes, -1, eye, error);
  if (made <= 0) return made;
  out.eyes_source = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
  bytes = std::move(eye);
  return 1;
}

bool q3_demo_follow(Demo& d, int slot, std::string& error) {
  if (d.eyes_source == nullptr || g_make == nullptr) {
    error = "the demo holds one player's eye only";
    return false;
  }
  std::vector<uint8_t> eye;
  if (g_make(*d.eyes_source, slot, eye, error) <= 0) return false;
  Demo next;
  if (!open_demo(std::move(eye), next, error)) return false;
  // To the moment the old eye stood at: the two eyes' frames are the same server frames only
  // while both players are in, so the clock is what is matched.
  const double at = d.state.time;
  while (next.state.frames == 0 || next.state.time < at) {
    const DemoRead r = next_frame(next, error);
    if (r == DemoRead::error) return false;
    if (r == DemoRead::end) break;
  }
  next.eyes_source = std::move(d.eyes_source);
  next.layers = std::move(d.layers);
  next.inner_name = std::move(d.inner_name);
  next.replay_v2 = d.replay_v2;
  next.track = slot;
  d = std::move(next);
  return true;
}

}  // namespace shooters_edge::client
