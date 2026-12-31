// QUAKE II'S ARSENAL AS ITS BOTS READ IT: its weapons as the bots aim and score them, its items as
// rows off its rules' own item table, its ammunitions by their place in its rules; the base game's,
// or with a mission pack's own weapons, ammunitions and items on top (The Reckoning's, Ground
// Zero's), or with our own weapons in the base game's places (`cr_items se`). Its row of the bots'
// module table (q2_module.cpp) hands it to the shared seats.
//
// ge:summary Quake II's arsenal as its bots read it, a mission pack's on top
// ge:keywords q2-arsenal q2_arsenal bot-arsenal q2 reckoning ground-zero ion-ripper phalanx
// ge:skill bots shooter
// ge:test tests/shooters_edge_q2_nav_test.cpp
#pragma once

#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/games/q2/defs/q2_pack.hpp"

namespace shooters_edge::bots {

namespace gc = ge::classic;

// Quake II's arsenal: the base game's, or with mission pack `pack`'s own on top (its maps lay them
// down).
const BotArsenal& q2_arsenal(gc::Q2Pack pack = gc::Q2Pack::base);
// The base game's with ours in its weapons' places (games/q2/server/q2_own_arms.hpp): our shots'
// speeds, clocks and costs, and our most of each ammunition.
const BotArsenal& q2_own_arsenal();

}  // namespace shooters_edge::bots
