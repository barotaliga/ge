// The parts Quake's campaign monsters play (classic/monster_parts.hpp): who stands for whom when
// classic remix puts another game's monsters in its maps, or its own in another's. Its two
// end-of-episode bosses play none: a map's own triggers drive those fights.
//
// ge:summary The parts Quake's monsters play, for cr_monsters
// ge:keywords q1 monster-parts q1-monster-parts cr_monsters remix role
// ge:skill classic shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include "shooters_edge/classic/monster_parts.hpp"

namespace ge::classic {

inline constexpr PlaysPart kQ1MonsterParts[] = {
    {"monster_army", MonsterPart::rifleman},        {"monster_dog", MonsterPart::hound},
    {"monster_enforcer", MonsterPart::trooper},     {"monster_knight", MonsterPart::blades},
    {"monster_ogre", MonsterPart::brute},           {"monster_ogre_marksman", MonsterPart::brute},
    {"monster_hell_knight", MonsterPart::champion}, {"monster_wizard", MonsterPart::flyer},
    {"monster_zombie", MonsterPart::ghoul},         {"monster_demon1", MonsterPart::leaper},
    {"monster_shalrath", MonsterPart::homing},      {"monster_shambler", MonsterPart::giant},
    {"monster_fish", MonsterPart::swimmer},         {"monster_tarbaby", MonsterPart::odd},
};

}  // namespace ge::classic
