// The parts Quake II's campaign monsters play (classic/monster_parts.hpp): who stands for whom
// when classic remix puts another game's monsters in its maps, or its own in another's. Its bosses
// play none: a map's own triggers drive those fights.
//
// ge:summary The parts Quake II's monsters play, for cr_monsters
// ge:keywords q2 monster-parts q2-monster-parts cr_monsters remix role
// ge:skill classic shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include "shooters_edge/classic/monster_parts.hpp"

namespace ge::classic {

inline constexpr PlaysPart kQ2MonsterParts[] = {
    {"monster_soldier", MonsterPart::rifleman},   {"monster_soldier_light", MonsterPart::hound},
    {"monster_infantry", MonsterPart::trooper},   {"monster_soldier_ss", MonsterPart::trooper},
    {"monster_berserk", MonsterPart::blades},     {"monster_gunner", MonsterPart::brute},
    {"monster_gladiator", MonsterPart::champion}, {"monster_flyer", MonsterPart::flyer},
    {"monster_hover", MonsterPart::flyer},        {"monster_parasite", MonsterPart::ghoul},
    {"monster_mutant", MonsterPart::leaper},      {"monster_chick", MonsterPart::homing},
    {"monster_tank", MonsterPart::giant},         {"monster_tank_commander", MonsterPart::giant},
    {"monster_flipper", MonsterPart::swimmer},    {"monster_floater", MonsterPart::odd},
    {"monster_medic", MonsterPart::medic},        {"monster_brain", MonsterPart::brain},
};

}  // namespace ge::classic
