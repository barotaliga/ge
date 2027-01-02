// WHO HEARS A SHOT. Noise fills the room it is made in and goes on through every open line between
// two rooms; a shut door stops it. A line marked to stop sound lets it through once: past a second
// such line it dies. A room remembers who made the last noise it heard, for good, and whoever waits
// there later asks for it.
//
// ge:summary Noise spreading from room to room through open lines, and who a room heard last
// ge:keywords noise alert hear hearing sound-flood sound-block stops-sound heard spread_noise
// ge:skill gen1
// ge:test tests/gen1_noise_test.cpp
#pragma once

#include <vector>

#include "gen1/level.hpp"

namespace ge::gen1 {

struct Noise {
  std::vector<int> heard;  // by room: the body that made the last noise it heard, or kNone

  // Kept by `spread_noise`: the rooms this noise came to, those to go on from, and those behind a
  // line that stops sound.
  std::vector<bool> reached;
  std::vector<int> going, behind;

  int heard_in(int room) const { return heard.empty() ? kNone : heard[size_t(room)]; }
  template <class Io>
  friend void describe(Io& io, Noise& v) {
    io(v.heard);
  }
};

// `maker` is heard in `room` and in every room its noise reaches from there.
void spread_noise(const Level& level, Noise& noise, int room, int maker);

}  // namespace ge::gen1
