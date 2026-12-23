// One player's eye of a recorded match in the window (rtcw_match_eyes.hpp).
//
// ge:summary Return to Castle Wolfenstein's replay file opened as an eye, changed at its moment
// ge:keywords rtcw match eyes replay-file eyes_source catch-up same-level server-id
// ge:skill shooter replay
// ge:test tests/rtcw_tv_node_test.cpp
#include "shooters_edge/rtcw/client/rtcw_match_eyes.hpp"

#include <utility>

#include "replay/stream.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"

namespace shooters_edge::client {

namespace {

// Whether `d` has come to the moment `mark` shows: on the same level of the server's, as late.
bool caught_up(const Demo& d, const Demo& mark) {
  return d.state.frames > 0 && rtcw_play_level(d) == rtcw_play_level(mark) &&
         d.state.time >= mark.state.time;
}

}  // namespace

RtcwMatchEyes& rtcw_match_eyes() {
  static RtcwMatchEyes eyes;
  return eyes;
}

std::unique_ptr<LiveEye> rtcw_eyes_live(std::span<const uint8_t> stream) {
  const auto make = rtcw_match_eyes().live;
  return make ? make(stream) : nullptr;
}

int rtcw_eyes_open(std::vector<uint8_t>& bytes, Demo& out, std::string& error) {
  const auto make = rtcw_match_eyes().recording;
  if (!make || !ge::replay::is_stream(bytes)) return 0;
  auto match = std::make_shared<std::vector<uint8_t>>(std::exchange(bytes, {}));
  const int made = make(*match, -1, bytes, error);
  if (made > 0)
    out.eyes_source = std::move(match);
  else
    bytes = std::move(*match);  // left as it came, for another game to look at
  return made;
}

bool rtcw_eyes_change(Demo& d, int slot, std::string& error) {
  const auto make = rtcw_match_eyes().recording;
  if (!make || !d.eyes_source) {
    error = "This recording holds one player's view only.";
    return false;
  }
  std::vector<uint8_t> bytes;
  Demo other;
  if (make(*d.eyes_source, slot, bytes, error) != 1 ||
      !open_demo(std::move(bytes), other, error, d.state.module))
    return false;
  while (!caught_up(other, d)) {
    const DemoRead read = next_frame(other, error);
    if (read == DemoRead::frame) continue;
    if (read == DemoRead::end) error = "That player is not in the match any more.";
    return false;
  }
  other.track = slot;
  other.replay_v2 = d.replay_v2;
  other.eyes_source.swap(d.eyes_source);
  other.layers.swap(d.layers);
  other.inner_name.swap(d.inner_name);
  std::swap(d, other);
  return true;
}

}  // namespace shooters_edge::client
