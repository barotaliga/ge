// A SAMPLE OF LENT MONSTERS for the tests (classic/lent_monsters.hpp): a rifleman, one that hits,
// throws and gets up again, and one that leaps, by three of the names
// profiles/remix_monsters.hpp asks Return to Castle Wolfenstein's module for, in the figures, clips
// and sounds its packs hold. THE NUMBERS ARE ROUND ONES OF OUR OWN, and they decide by the shared
// default; the game's numbers and minds are its module's (`GameModule::lends_monsters`).
//
// ge:summary Sample lent monsters with round numbers, for tests of cr_monsters
// ge:keywords lent-sample lent-monsters sample-monsters cr_monsters rtcw lent-numbers
// ge:skill classic labs
// ge:test tests/shooters_edge_lent_monsters_test.cpp
#pragma once

#include "shooters_edge/classic/lent_monsters.hpp"

namespace shooters_edge::labs {

inline constexpr ge::classic::LentRun kSampleRifleRuns[] = {
    {.name = "stand", .legs = "alert_idle_2h", .frames = 20},
    {.name = "walk", .legs = "alert_walk_2h", .frames = 20},
    {.name = "run", .legs = "alert_run_2h", .frames = 6},
    {.name = "fire", .legs = "firing_machinegun", .frames = 8},
    {.name = "pain", .legs = "pain_chest", .frames = 6, .once = true},
    {.name = "deatha", .legs = "death_machinegun_1", .frames = 16, .once = true, .armed = false},
    {.name = "deathb", .legs = "death_gut", .frames = 16, .once = true, .armed = false},
};
inline constexpr ge::classic::LentAttack kSampleRifleAttacks[] = {
    {.strike = ge::classic::LentStrike::rounds,
     .run = 3,
     .shots = 5,
     .windup_s = 0.3f,
     .every_s = 0.1f,
     .recover_s = 0.4f,
     .damage = 4,
     .spread = 0.05f,
     .reach = 2000,
     .fire_sound = "weapons/mp40/mp40f1.wav",
     .death = "was shot by a soldier"},
};

inline constexpr ge::classic::LentRun kSampleRiserRuns[] = {
    {.name = "stand", .legs = "alert_idle", .frames = 20},
    {.name = "walk", .legs = "walk_1", .frames = 16},
    {.name = "run", .legs = "run", .frames = 10},
    {.name = "hit", .legs = "attack1", .frames = 10},
    {.name = "throw", .legs = "attack5", .frames = 14},
    {.name = "pain", .legs = "pain1", .frames = 6, .once = true},
    {.name = "death", .legs = "death_1", .frames = 20, .once = true},
    {.name = "rise", .legs = "revive", .frames = 20, .once = true},
};
inline constexpr ge::classic::LentAttack kSampleRiserAttacks[] = {
    {.strike = ge::classic::LentStrike::blow,
     .run = 3,
     .windup_s = 0.5f,
     .recover_s = 0.5f,
     .damage = 10,
     .damage_most = 14,
     .reach = 64,
     .kick = 100,
     .death = "was clawed by a zombie"},
    {.strike = ge::classic::LentStrike::spirit,
     .run = 4,
     .windup_s = 0.8f,
     .recover_s = 0.6f,
     .damage = 12,
     .speed = 400,
     .reach = 1200,
     .nearest = 200,
     .missile = "models/powerups/ammo/tesla.md3",
     .death = "was taken by a spirit"},
};

inline constexpr ge::classic::LentRun kSampleLeaperRuns[] = {
    {.name = "stand", .legs = "legs_idle", .torso = "torso_stand", .frames = 10},
    {.name = "walk", .legs = "legs_walk", .torso = "torso_stand", .frames = 8},
    {.name = "run", .legs = "legs_run", .torso = "torso_stand", .frames = 5},
    {.name = "leap", .legs = "legs_jump", .torso = "torso_attack", .frames = 8},
    {.name = "death", .legs = "both_death1", .frames = 16, .once = true},
};
inline constexpr ge::classic::LentAttack kSampleLeaperAttacks[] = {
    {.strike = ge::classic::LentStrike::leap,
     .run = 3,
     .windup_s = 0.2f,
     .recover_s = 0.6f,
     .damage = 20,
     .speed = 600,
     .rise = 250,
     .reach = 400,
     .nearest = 80,
     .death = "was torn by a loper"},
};

inline constexpr ge::classic::LentMonster kSampleMonsters[] = {
    {.name = "ai_soldier",
     .title = "a soldier",
     .folder = "models/players/infantryss/",
     .skin = "default",
     .weapon = "models/weapons2/mp40/mp40.mdc",
     .runs = kSampleRifleRuns,
     .first_pain = 4,
     .pains = 1,
     .first_death = 5,
     .deaths = 2,
     .attacks = kSampleRifleAttacks,
     .health = {30, 40, 50, 60}},
    {.name = "ai_zombie",
     .title = "a zombie",
     .folder = "models/players/zombie/",
     .skin = "default",
     .runs = kSampleRiserRuns,
     .first_pain = 5,
     .pains = 1,
     .first_death = 6,
     .deaths = 1,
     .gets_up = 7,
     .attacks = kSampleRiserAttacks,
     .health = {80, 100, 120, 140},
     .walk_speed = 40,
     .run_speed = 100,
     .rises = 1},
    {.name = "ai_loper",
     .title = "a loper",
     .folder = "models/players/loper/",
     .skin = "default",
     .runs = kSampleLeaperRuns,
     .first_death = 4,
     .deaths = 1,
     .attacks = kSampleLeaperAttacks,
     .health = {100, 120, 140, 160},
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 32},
     .run_speed = 240},
};
inline constexpr ge::classic::LentMonsters kSampleLentMonsters{.kinds = kSampleMonsters};

}  // namespace shooters_edge::labs
