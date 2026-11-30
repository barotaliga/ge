// A client's stage on its way into a game (client_stage.hpp).
//
// ge:summary A game client's stage named
// ge:keywords client-stage client_stage_name
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/net/client_stage.hpp"

namespace shooters_edge::net {

const char* client_stage_name(ClientStage s) {
  switch (s) {
    case ClientStage::challenge:
      return "challenge";
    case ClientStage::connect:
      return "connect";
    case ClientStage::signon:
      return "signon";
    case ClientStage::active:
      return "active";
    case ClientStage::dropped:
      return "dropped";
  }
  return "?";
}

}  // namespace shooters_edge::net
