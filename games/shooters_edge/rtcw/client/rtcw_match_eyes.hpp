// A MATCH EVERYONE WAS RECORDED IN, WATCHED AS ONE OF ITS PLAYERS: a server's replay file opened in
// the window as the lowest player's eye, another player's taken up where the last one stood
// (`demo_track`), and a broadcast watched as it comes.
//
// The playback (rtcw_demo_play.hpp) reads one player's recording. What makes one out of a whole
// match is the network half's (rtcw/net/rtcw_tv_eye.hpp), which this half may not call: it hands
// its two makers over with `rtcw_match_eyes` when it is linked. Without them a replay file is not
// this game's to open, and only plain recordings play.
//
// ge:summary Return to Castle Wolfenstein's replay file played as one player's eye, and changed
// ge:keywords rtcw match eyes replay-file ged pov demo_unwrap demo_follow demo_track live-eye
// ge:keywords rtcw_match_eyes rtcw_eyes_open rtcw_eyes_change rtcw_eyes_live
// ge:skill shooter replay
// ge:test tests/rtcw_tv_node_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"

namespace shooters_edge::client {

struct RtcwMatchEyes {
  // `slot`'s recording (-1: the lowest player's) out of the file `match`: 1 made, 0 the file is
  // another game's, -1 refused (`error`).
  int (*recording)(std::span<const uint8_t> match, int slot, std::vector<uint8_t>& out,
                   std::string& error) = nullptr;
  std::unique_ptr<LiveEye> (*live)(std::span<const uint8_t> stream) = nullptr;
};
// The makers in use; the network half fills them in.
RtcwMatchEyes& rtcw_match_eyes();

// The module's calls (client_module.hpp's `demo_unwrap`, `demo_follow`, `live_eye`).
int rtcw_eyes_open(std::vector<uint8_t>& bytes, Demo& out, std::string& error);
bool rtcw_eyes_change(Demo& d, int slot, std::string& error);
std::unique_ptr<LiveEye> rtcw_eyes_live(std::span<const uint8_t> stream);

}  // namespace shooters_edge::client
