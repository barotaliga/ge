// THINGS ANOTHER GAME'S MODULE LENDS IN QUAKE III ARENA'S RULES (classic remix's `cr_items`, the
// `sv_wear` the rules wear; classic/lent_things.hpp): a wear (q3_worn_arms.hpp) made at run time,
// its rows, items and clocks the lender's numbers, as every other wear is made from a table.
//
// - **The weapons** take a slot each, all but the BFG's: the gauntlet's swings a blade on the
//   press, whose cut lands after the swing (`q3_lent_turn`); the rest fire by their rows
//   (`Q3Wear::by_row`) at the lender's own pace.
// - **The items**: the armours onto one count up to the lender's most, a blow taken at the share
//   of the best piece worn; the health and the boxes by the lender's amounts and limits; a weapon
//   lying on the map with the rounds the lender puts in it. The rockets' box, the shards' points,
//   the mega health, the powers and the rounds a player starts with stay the game's.
// - **A flamethrower** in the lightning gun's slot burns by the shared fire (server/lent_fire.hpp),
//   a step a game frame (`q3_lent_frame`).
//
// ge:summary Another game's lent weapons, armour, ammunition and health in Quake III Arena's rules
// ge:keywords cr_items rtcw sv_wear lent-wear q3_lent_wear lent-things q3 knife flamethrower
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_lent_arms_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/classic/lent_things.hpp"

namespace shooters_edge::server {

struct Q3Ent;
struct Q3Game;
struct Q3Wear;

// The wear `items`'s module lends, or null when it lends nothing or has no place here. Made once
// and kept.
const Q3Wear* q3_lent_wear(std::string_view items);
// The lent thing in weapon `weapon`'s slot of `wear`; null for another wear or the game's own.
const ge::classic::LentArm* q3_lent_arm(const Q3Wear* wear, int weapon);

// A player's turn: the cut of a blade swung lands.
void q3_lent_turn(Q3Game& g, Q3Ent& e);
// A game frame: the fire flies on.
void q3_lent_frame(Q3Game& g);
// Player `e`'s body shown burning until `ms` from now (`kQ3EfAlight`): the look alone, no harm.
void q3_set_alight(Q3Game& g, Q3Ent& e, int32_t ms);

}  // namespace shooters_edge::server
