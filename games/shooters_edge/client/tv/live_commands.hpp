// THE PLAYERS' COMMANDS IN A BROADCAST AS IT GROWS: a TV stream of our servers holds what every
// player asked for (engine/replay/commands.hpp's track) beside the match's frames. The demo played
// from the stream takes the frames; this reads the commands of the same blocks, for whoever records
// or shows the player being watched (client/demos/watched_moments.hpp).
//
// ge:summary The players' commands read off a live broadcast, block by block
// ge:keywords live-commands tv-stream commands-track watched-player controls_record broadcast
// ge:skill net replay
// ge:test tests/shooters_edge_tv_live_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "replay/commands.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/demos/part_clock.hpp"

namespace shooters_edge::client {

struct LiveEye;

class LiveCommands {
 public:
  // The whole blocks of `stream` not read yet: their commands added to `fresh`, timed by the clock
  // the demo goes by (`eye` knows how far that is ahead; null: `clock` does).
  void more(std::span<const uint8_t> stream, const LiveEye* eye, const BroadcastClock& clock = {});
  // Whether the broadcast has them at all; known once its header came.
  bool any() const { return track_ != 0; }
  const ge::replay::CommandLayout& layout() const { return layout_; }

  std::vector<ge::replay::TimedCommand> fresh;  // for the taker to clear

 private:
  ge::replay::StreamReader reader_;
  ge::replay::CommandLayout layout_;
  uint32_t track_ = 0;
  bool opened_ = false, over_ = false;
};

}  // namespace shooters_edge::client
