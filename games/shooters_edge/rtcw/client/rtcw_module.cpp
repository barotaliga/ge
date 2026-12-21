// Return to Castle Wolfenstein's client row: its adapter, found by the game's id.
//
// ge:summary Return to Castle Wolfenstein's client module row: its id and its adapter
// ge:keywords rtcw client-module client_module rtcw_client_module adapter registration
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/rtcw/client/rtcw_adapter.hpp"

namespace shooters_edge::client {

extern const ClientModule rtcw_client_module;
const ClientModule rtcw_client_module{.id = "rtcw", .adapter = &rtcw_adapter};

}  // namespace shooters_edge::client
