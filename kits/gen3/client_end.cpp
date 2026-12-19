// The client end's part that holds no game record: its stages' names.
//
// ge:summary The client end's record-free part: the stages' names
// ge:keywords client-end client-stage client_stage_name
// ge:skill gen3 net
// ge:test tests/gen3_client_end_test.cpp
#include "gen3/client_end.hpp"

namespace ge::gen3 {

const char* client_stage_name(ClientStage s) {
  switch (s) {
    case ClientStage::idle:
      return "idle";
    case ClientStage::asking:
      return "asking";
    case ClientStage::connecting:
      return "connecting";
    case ClientStage::connected:
      return "connected";
    case ClientStage::primed:
      return "primed";
    case ClientStage::active:
      return "active";
  }
  return "?";
}

}  // namespace ge::gen3
