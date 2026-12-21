// Return to Castle Wolfenstein's client row: its adapter and its settings, found by the
// game's id.
//
// ge:summary Return to Castle Wolfenstein's client module row: its id, adapter and settings
// ge:keywords rtcw client-module client_module rtcw_client_module adapter registration
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp

#include "console/console.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/rtcw/client/rtcw_cvars_map.hpp"

namespace shooters_edge::client {

namespace {

void add_settings(ge::console::Console& c, GameCvarValues&, const GameBindings& b) {
  if (b.q3fx != nullptr) add_rtcw_map_cvars(c.cvars(), *b.q3fx);
}

}  // namespace

extern const ClientModule rtcw_client_module;
const ClientModule rtcw_client_module{
    .id = "rtcw", .adapter = &rtcw_adapter, .add_cvars = &add_settings};

}  // namespace shooters_edge::client
