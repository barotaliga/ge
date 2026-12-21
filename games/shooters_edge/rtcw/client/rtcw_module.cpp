// Return to Castle Wolfenstein's row of the client's game module table (client/client_module.hpp):
// what the shared client asks the game. Today its adapter (rtcw_adapter.hpp): the window finds
// the game's files through it, and a build of this game alone has a game to open.
//
// ge:summary Return to Castle Wolfenstein's client module row: its adapter for the window
// ge:keywords rtcw client-module rtcw_client_module adapter
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/rtcw/client/rtcw_adapter.hpp"

namespace shooters_edge::client {

extern const ClientModule rtcw_client_module;
const ClientModule rtcw_client_module{
    .id = "rtcw",
    .adapter = &rtcw_adapter,
};

}  // namespace shooters_edge::client
