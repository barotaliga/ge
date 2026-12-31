// QUAKE II'S GRAPPLE AND TECHS IN QUAKE III ARENA'S RULES (classic remix, `cr_grapple q2` and
// `cr_techs q2`, told as the server's `sv_grapple` and `sv_techs`), each by the numbers every host
// of them reads (games/q2/defs/q2_hook.hpp, games/q2/defs/q2_tech_rules.hpp):
//
// - **The hook** is this game's own grapple thrown from a key (`hook`, `unhook`) whatever weapon is
//   up: its missile, its landing, its pull and its kill's words, at Quake II's speed and harm. It
//   lets go of flesh, and no fall hurts who hangs on it or has just let go. What it pulls at is
//   told in the player state (`kQ3StatHookSpeed`), so a client foresees the same swing.
// - **The techs**: one of each somewhere on the map, one to a player, carried in his player state
//   (`kQ3StatTech`), thrown by `drop tech` and flung when he dies or leaves.
//
// ge:summary Quake II's grapple on a key and its techs in Quake III Arena's rules, for the remix
// ge:keywords q3 grapple hook unhook techs cr_grapple cr_techs sv_grapple sv_techs classic-remix
// ge:keywords kq3stattech kq3stathookspeed drop-tech q3_flag_frame
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_flag_things_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

// As a map starts: which of the two this map has, and their models and sounds told.
void q3_flag_start(Q3Game& g);
// A game frame: the techs kept whole.
void q3_flag_frame(Q3Game& g);

// The player's `hook`, `unhook` and `drop tech`.
void q3_hook_throw(Q3Game& g, Q3Ent& e);
void q3_hook_let_go(Q3Game& g, Q3Ent& e);
void q3_tech_drop(Q3Game& g, Q3Ent& e);

// A thrown hook met something: true when it is dealt with (the sky or flesh took it), false when it
// bites as this game's own does.
bool q3_hook_met(Q3Game& g, Q3Ent& hook, bool flesh);
void q3_hook_bit(Q3Game& g, const Q3Ent& hook);
// Whether a fall may not hurt him now.
bool q3_hook_softens(const Q3Game& g, const Q3Ent& e);

void q3_tech_touch(Q3Game& g, Q3Ent& tech, Q3Ent& other);
// He died or left: his tech is flung.
void q3_tech_lost(Q3Game& g, Q3Ent& e);
// A living player's turn.
void q3_tech_turn(Q3Game& g, Q3Ent& e);
void q3_tech_fired(Q3Game& g, Q3Ent& e);
// What `by`'s tech makes of the harm he does, and what `target`'s lets through of what his armour
// left.
int32_t q3_tech_does(const Q3Game& g, const Q3Ent& by, int32_t damage);
int32_t q3_tech_lets_through(Q3Game& g, Q3Ent& target, int32_t take);

}  // namespace shooters_edge::server
