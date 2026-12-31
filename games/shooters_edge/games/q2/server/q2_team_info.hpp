// A QUAKE II PLAYER'S TEAM LINE (genres/shooter/team_overlay.hpp): what his team is told of him
// twice a second: where he stands, his health and armour, and the gear the rules know: the
// weapons' word, the rounds for the best of them, the armour's class and the powerups' letters.
//
// - **The word**: the best weapon he holds by its short name, in this order: BFG, RG (railgun),
//   RL, HB (hyperblaster), CG (chaingun), GL, SSG, MG, SG; the railgun and the rocket launcher
//   both are "RLRG". Wearing Quake's weapons (classic remix), Quake's own word: "RLG", "RL",
//   "LG", then GL, SNG, SSG, NG, SG.
// - **The rounds**: of the first weapon in that order; -1 when he holds only the blaster or axe.
// - **The class**: the jacket 1, the combat armour 2, the body armour 3.
// - **The powerups**: Q the quad, I invulnerability.
//
// ge:summary A Quake II player's team line: place, health, armour, weapons' word, rounds, powerups
// ge:keywords q2 team-info sq_team_info team-overlay teaminfo tinfo best-weapon rlrg armour-class
// ge:skill shooter net
// ge:test tests/shooters_edge_q2_team_info_test.cpp
#pragma once

#include "shooter/team_overlay.hpp"

namespace shooters_edge::server {

struct Q2Server;

// Player `slot`'s line at the rules' time now.
ge::shooter::TeamInfo sq_team_info(const Q2Server& s, int slot);

}  // namespace shooters_edge::server
