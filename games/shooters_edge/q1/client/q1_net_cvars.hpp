// QUAKE'S OWN JOIN SETTINGS: what a QuakeWorld connect asks of a server, registered while it is
// the game loaded (q1_cvars.hpp's `add_q1_cvars`):
//
// - `cl_novweps` keeps its servers from showing the weapons players carry (the connect leaves the
//   visible weapons' bit out: net/remote.cpp);
// - `cl_pext_weaponprediction` and `cl_pext_lagteleport` ask for the protocol's extensions;
// - `cl_native` joins our own servers through the engine's secure link;
// - `w_switch` and `b_switch` are its servers' switch rules, user info a server reads on a pickup
//   (Quake II has none);
// - `cl_net_clientport` is its spelling of the client's own port.
//
// ge:summary Quake's join settings: what a connect asks for, the switch rules, the client's port
// ge:keywords q1 qw cvars add_q1_net_cvars cl_novweps cl_pext_weaponprediction cl_pext_lagteleport
// ge:keywords cl_native w_switch b_switch cl_net_clientport join-settings
// ge:skill console net
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include "console/console.hpp"

namespace shooters_edge::client {

void add_q1_net_cvars(ge::console::Console& c);

}  // namespace shooters_edge::client
