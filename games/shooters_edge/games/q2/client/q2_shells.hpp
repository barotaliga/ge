// QUAKE II'S SPENT SHELLS: the cases each of its guns' flash values throws, a player's or a
// monster's (client/effects/shells.hpp has the throw; the client's module row answers with this).
//
// ge:summary Quake II's spent shells by a gun's flash value, a player's or a monster's
// ge:keywords q2 shells flash-ejection flash-value monster-flash heavy-guns
// ge:skill shooter enhance
// ge:test tests/shooters_edge_shells_test.cpp
#pragma once

#include "shooters_edge/client/effects/shells.hpp"

namespace shooters_edge::client {

// A flash value's, a player's (the silenced bit stripped) or a monster's; null for none.
const Ejection* q2_flash_ejection(int value, bool monster);

}  // namespace shooters_edge::client
