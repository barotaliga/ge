// THE CAMPAIGN IN C++: the single-player game (the single-player form) as a native program
// (quakec/native.hpp) on the campaign host, each function the rule it replaces in the campaign's
// QC, statement for statement, so a game plays the same.
//
// It shares the arena's rules (common_*.cpp, compiled a second time against campaign_decl.hpp)
// and adds its own: campaign_glue (the form's ways, the spawn parms, spawn points, the jump),
// campaign_world (worldspawn, the intermission, exits, secrets, runes, keys), campaign_ai (the
// monsters' minds), campaign_monsters and campaign_monsters_big (the roster), campaign_bosses
// (the bosses, the lightning, teleports) and campaign_set_pieces (trains, secret doors, boxes,
// traps, bubbles, ambient sounds) and campaign_lent (a monster another game's module lends).
//
// ge:summary The campaign's single-player rules written in C++ as a native program
// ge:keywords campaign native-campaign native-rules single-player rules-declaration
// ge:keywords native_campaign
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#pragma once

#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/sim/rules_api.hpp"

namespace shooters_edge::server {

// The campaign's declaration: its globals, fields, strings and functions, on the single-player
// form. `lent`: another game's monsters it may be asked to run (`monster_lent`,
// rules_campaign_lent.hpp), which must live as long as the program made of it; none, and each such
// is the campaign's own it stood for.
const se_rules_v1& campaign_rules(const ge::classic::LentMonsters* lent = nullptr);

}  // namespace shooters_edge::server
