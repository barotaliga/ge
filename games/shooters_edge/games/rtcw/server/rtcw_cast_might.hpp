// HOW HARD THIS GAME'S CHARACTERS ARE (classic/monster_might.hpp), and an older game's monster made
// as hard as the one whose place it takes (`sv_monsters` with `cr_monsters_match`).
//
// - **A character's health** is what its level gives it, so it is asked for and not kept here.
// - **Its damage a second** is its lent row's (rtcw_lent_monsters.hpp): the same attacks, counted
//   the same way, whichever of the two games' maps the pair meets on. A soldier counts by the gun
//   in his hands, as he is lent: one with a pistol is the officer, one with a rifle the sniper.
//   Other characters have one row each, whatever they hold.
// - **Quake's walking dead** is matched in its health too: here it does not mend after a hit but
//   falls, gets up and stays down in the end (rtcw_worn_casts.hpp).
//
// ge:summary A campaign character's damage a second, and a guest monster matched to it
// ge:keywords rtcw rtcw_cast_harm rtcw_guest_matched monster-might cr_monsters_match sv_monsters
// ge:keywords guest monster-balance damage-per-second
// ge:skill classic shooter
// ge:test tests/rtcw_cast_might_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/classic/monster_might.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

namespace shooters_edge::server {

// The lent row (`ai_soldier`, ...) that fights as `character` with `weapon` does; "" for one no row
// stands for.
std::string_view rtcw_cast_fights_as(ge::classic::RtcwCastCharacter character, int32_t weapon);

// Its points a second while it attacks; 0 when unknown.
float rtcw_cast_harm(ge::classic::RtcwCastCharacter character, int32_t weapon);

// What the older game's monster `guest` (its class name) is given in the place of a `character`
// with `weapon` and `health`.
ge::classic::MonsterMatch rtcw_guest_matched(std::string_view guest,
                                             ge::classic::RtcwCastCharacter character,
                                             int32_t weapon, int32_t health);

}  // namespace shooters_edge::server
