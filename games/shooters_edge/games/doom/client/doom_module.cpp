// Doom's row of the client's game module table (client/module/client_module.hpp): this far its
// adapter alone, with which a build of Doom opens its window and its menu.
//
// ge:summary Doom's client module row: its adapter
// ge:keywords doom client-module doom_client_module adapter
// ge:skill shooter
// ge:test tests/doom_install_test.cpp
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/doom/client/doom_adapter.hpp"

namespace shooters_edge::client {

extern const ClientModule doom_client_module;

const ClientModule doom_client_module{.id = "doom", .adapter = &doom_adapter};

}  // namespace shooters_edge::client
