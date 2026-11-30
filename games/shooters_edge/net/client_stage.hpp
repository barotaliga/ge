// A CLIENT'S STAGE on its way into a game, the same for every game's client (QuakeWorld's and
// Quake II's): asking for a challenge, connecting, following the signon, playing, dropped.
//
// ge:summary A game client's stage on the way in, shared by every game's client
// ge:keywords client-stage challenge connect signon active dropped client_stage_name
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::net {

enum class ClientStage : uint8_t {
  challenge,  // asking for a challenge
  connect,    // asking to connect
  signon,     // connected: following the signon
  active,     // begun: playing
  dropped,    // refused or disconnected
};
const char* client_stage_name(ClientStage s);

}  // namespace shooters_edge::net
