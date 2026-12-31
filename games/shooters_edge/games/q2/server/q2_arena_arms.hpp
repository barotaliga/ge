// QUAKE III ARENA'S WEAPONS IN QUAKE II'S RULES (classic remix's `cr_items q3`, the `sv_wear q3`
// the rules wear): Quake III Arena's nine fired whole, never Quake II's weapons dressed as them.
// The rules stay Quake II's (the armour, the items' timing, the half a blast takes of its own
// shooter); the weapons are Quake III Arena's: its rows (q2_combat.hpp's `sq_arena_row`, the
// numbers shooters_edge/games/q3/defs/q3_arms.hpp holds), its shots, its missiles, and its rules
// for landing them on a body (genres/shooter/hit_rules.hpp's `kQ3Hits`: the box a line meets, how
// near it stops, what a blast reaches and by how much, the push a blow gives).
//
// - **The kit**: a player spawns with the gauntlet and the machinegun and 100 bullets, the
//   machinegun in hand, and carries up to 200 of each ammunition.
// - **The items** (`sq_arena_take`): each of Quake II's weapons and ammunition gives the weapon of
//   its role and Quake III Arena's own amount: the shotguns the shotgun with 10 shells, the
//   machinegun 40 bullets, the chaingun the lightning gun with 100 cells, the launchers theirs
//   with 10 each, the hyperblaster the plasma gun with 50 cells, the railgun its own with 10
//   slugs, the BFG its own with 20 cells; shells 10, bullets 50, grenades and rockets 5, cells 30,
//   slugs 10. The lightning gun, the plasma gun and the BFG share the cells. A weapon is kept as
//   the item that stands for it in its row.
// - **The shots** (`arena_fire`), each from the muzzle (the eye, 14 units along the view, cut to
//   whole units): the gauntlet's 32 units; the machinegun's bullet thrown round the aim; the
//   shotgun's eleven pellets in their seeded pattern, each a blow of its own; the lightning gun's
//   768 units, twice a step of the hand (its clock is half a step); the rail through up to four
//   players; the grenade lofted, the rocket, the plasma and the BFG's ball launched 50 ms on their
//   way.
// - **The missiles** (`arena_missile`): each harms what it meets by its hit and everything else
//   near by its blast; the grenade bounces off what is no body, keeping 0.65 of its speed, comes
//   to rest on a floor and bursts when its 2.5 s are up.
// - **Drawn and heard**: the shots' sounds are Quake III Arena's; a blast, a mark and a beam are
//   the records Quake II's wire has for them.
//
// ge:summary Quake III Arena's nine weapons fired whole by Quake II's rules under classic remix
// ge:keywords q3-arms arena-weapons remix-weapons cr_items sv_wear real-weapons q2 arena_fire
// ge:keywords arena_missile sq_arena_take sq_worn_take gauntlet rail-through pellets hit-set
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q3_arms_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_quake_arms.hpp"

namespace shooters_edge::server {

struct Q2Server;
struct Q2Player;
struct Q2Missile;

// What an item gives while another game's weapons are worn (q2_quake_arms.hpp states the fields).
using SqWornTake = SqQuakeTake;
SqWornTake sq_arena_take(int item);
// The same for whichever game's weapons `worn` names; the item's own for the rules' own.
SqWornTake sq_worn_take(SqArsenal worn, int item);

// Quake III Arena's carry limits and starting kit into a new body (`worn` set).
void sq_arena_body(SqBody& body);
// Its choice of a weapon when the one in hand runs dry: the last in its order it can fire, the
// gauntlet when none.
int arena_best_weapon(const SqBody& body);

// The sounds its weapons make beyond each row's own (the server registers them).
inline constexpr const char* kArenaArmSounds[] = {"weapons/grenade/hgrenb1a.wav"};

// Whether the server wears Quake III Arena's weapons, read from `sv_wear` as a map starts.
bool arena_arms_worn(const Q2Server& s);
// A spawn's hand: the machinegun.
void arena_arms_spawn(Q2Server& s, int slot);
// The shot(s) of the weapon in `slot`'s hand this step (its ammunition already taken).
void arena_fire(Q2Server& s, int slot, int shots);
// Moves one of Quake III Arena's missiles a frame; false for any other kind.
bool arena_missile(Q2Server& s, Q2Missile& m);
// The words a kill by its weapon `w` reads ("<victim> <words> <killer><tail>"); `blast`: by a
// missile's blast rather than its hit.
SqQuakeWords sq_arena_words(int w, bool blast);

}  // namespace shooters_edge::server
