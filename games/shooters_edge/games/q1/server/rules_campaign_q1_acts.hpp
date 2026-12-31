// Quake's monsters' attacks in the campaign: what its monsters' files call. Internal to the
// campaign's rules.
//
// ge:summary The campaign's calls into Quake's monsters' shared attacks: a step, a leap
// ge:keywords campaign q1_acts one-path monster-attack attack-step leap
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/games/q1/defs/q1_monster_attacks.hpp"
#include "shooters_edge/games/q1/server/rules_campaign_decl.hpp"

namespace shooters_edge::server::rules::campaign {

// One tenth of `kind`'s attack, `think` again after it: the frame shown, what the shared code does
// in it. False when that was its last (`attack_step`: and it runs again).
bool attack_on(A& q, Fn think, std::string_view kind, ge::classic::q1_acts::Slot slot);
void attack_step(A& q, Fn think, std::string_view kind, ge::classic::q1_acts::Slot slot);

// `kind`'s leap at its enemy, `touch` its contact in the air; and that contact: what takes damage,
// met at speed, is hurt once, dead of `words`.
void leap_at(A& q, std::string_view kind, Fn touch);
void leap_strikes(A& q, std::string_view kind, St words);

}  // namespace shooters_edge::server::rules::campaign
