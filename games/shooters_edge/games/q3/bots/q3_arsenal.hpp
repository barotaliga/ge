// QUAKE III ARENA'S ARSENAL AS ITS BOTS READ IT: its nine weapons as the bots aim and score them,
// its items as rows off the game's own item table, its ammunitions by weapon (a weapon's own
// ammunition is the bots' number one below the weapon's). Its row of the bots' module table
// (q3_module.cpp) hands it to the shared seats.
//
// ge:summary Quake III Arena's arsenal as its bots read it: weapons, item rows, ammunitions
// ge:keywords q3-arsenal q3_arsenal bot-arsenal q3 railgun lightning-gun plasma-gun bfg gauntlet
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_bots_test.cpp
#pragma once

#include "shooters_edge/bots/bot_table.hpp"

namespace shooters_edge::bots {

// Quake III Arena's arsenal.
const BotArsenal& q3_arsenal();

}  // namespace shooters_edge::bots
