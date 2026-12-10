// Quake's row of the client's game module table (client/client_module.hpp): its adapter, which
// the window, the web viewer and the demo video read Quake's content with, and nQuake's settings
// pack (`cfg_nquake`, nquake.hpp). Quake's own effects, HUD and demos are the shared client's
// defaults, so it fills no other hook.
//
// ge:summary Quake's row of the client module table: its adapter and nQuake's settings pack
// ge:keywords client-module q1 module-row adapter qw-adapter
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/q1/client/nquake.hpp"
#include "shooters_edge/q1/client/qw_adapter.hpp"

namespace shooters_edge::client {

extern const ClientModule q1_client_module;
const ClientModule q1_client_module{.id = "q1", .adapter = &qw_adapter, .preset = &kNquakePreset};

}  // namespace shooters_edge::client
