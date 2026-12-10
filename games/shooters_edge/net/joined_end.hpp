// WHAT THE SHARED REMOTE READS OF A GAME MODULE'S CLIENT END: the part of a module's own client
// (Quake II's `Q2ClientEnd`) the window's remote (remote.hpp) reads and sets without knowing
// the game: the stage, the sealed node's offer, the channel, the moves made, the level kept for
// `record`, the traffic and the voice. A module's end holds it as its first base; the module's
// network row (net_module.hpp) answers the rest.
//
// ge:summary The part of a game module's client end the shared remote reads: stage, channel, voice
// ge:keywords joined-end client-end game-module remote stage channel level-record net-history
// ge:keywords mic voice-on traffic
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "hud/net_graph.hpp"
#include "shooters_edge/net/client_stage.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

// Whether a scripted client (a test's, a lab's) speaks at a tick: every game's client takes one.
using ClientTalk = bool (*)(int tick, int seed);

struct JoinedEnd {
  // A sealed node's offer (net/native.hpp): the window's remote sets `token` (or `skip`) from the
  // player's account before the node connects.
  NativeJoin join;
  ClientStage stage = ClientStage::challenge;
  Channel ch;
  int tick = 0;  // the moves sent a second
  // The level so far as the game's recording, for `record` while joined (match_record.hpp):
  // `level_from` its byte where the newest level's first payload begins.
  std::vector<uint8_t>* level_record = nullptr;
  size_t level_from = 0;
  ge::hud::NetHistory net;  // each packet as it came, or not (scr_lag_draw, scr_netgraph)
  int64_t frames = 0, datagrams_in = 0, bytes_in = 0, bytes_out = 0;
  bool voice_on = false;      // the server said it takes this client's voice
  std::vector<float> mic_in;  // live_mic: the microphone's samples not yet cut
};

}  // namespace shooters_edge::net
