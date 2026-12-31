// A MATCH EVERYONE WAS RECORDED IN, WATCHED AS ONE OF ITS PLAYERS, or a broadcast watched as it
// comes: what the shared eye (client/demos/gen3_demo_eyes.hpp) is told of this game. The two makers
// of an eye are the network half's, handed over by games/rtcw/net/rtcw_tv_eye.cpp when it is
// linked.
//
// ge:summary Return to Castle Wolfenstein's replay file played as one player's eye, and changed
// ge:keywords rtcw match eyes replay-file ged pov demo_unwrap demo_follow demo_track live-eye
// ge:keywords rtcweyetraits rtcwdemoeyes gen3-demo-eyes
// ge:skill shooter replay
// ge:test tests/rtcw_tv_node_test.cpp
#pragma once

#include <string>

#include "shooters_edge/client/demos/gen3_demo_eyes.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"

namespace shooters_edge::client {

struct RtcwEyeTraits {
  static const auto* stream(const Demo& d) { return rtcw_match_stream(d); }
};
using RtcwDemoEyes = Gen3DemoEyes<RtcwEyeTraits>;

// The client module's `demo_follow`. A player out of the round watches another through his own eye,
// so the frame names that other as its player: an eye that is `slot`'s already is kept, never made
// over again on every frame he waits.
inline bool rtcw_demo_follow(Demo& d, int slot, std::string& error) {
  const auto* const stream = rtcw_match_stream(d);
  if (stream != nullptr && stream->game.client == slot) return true;
  return RtcwDemoEyes::follow(d, slot, error);
}

}  // namespace shooters_edge::client
