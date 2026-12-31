// The game's record of the watched player in its recordings (demo_record.hpp).
//
// ge:summary demo_record_for: the first client row that keeps a record of a recording
// ge:keywords demo_record demo_record_for client-modules
// ge:skill shooter replay
// ge:test tests/shooters_edge_q1_demo_status_test.cpp
#include "shooters_edge/client/demos/demo_record.hpp"

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

std::unique_ptr<DemoRecord> demo_record_for(const Demo& d) {
  for (const ClientModule* m : client_modules())
    if (m->demo_record != nullptr)
      if (std::unique_ptr<DemoRecord> r = m->demo_record(d); r != nullptr) return r;
  return nullptr;
}

}  // namespace shooters_edge::client
