// WHAT QUAKE II'S MONSTERS' BODIES DO AS THEY ATTACK (classic/creature_moves.hpp), the mission
// packs' among them: found by the model, so a monster another game borrows brings its own. The
// frames are the ones the rules play (q2_monster_poses.hpp); the spots are read off the models
// posed.
//
// ge:summary What Quake II's monsters' bodies do as they attack: frames, claws, muzzles, arms
// ge:keywords q2 monster attack wind-up berserker gladiator mutant brain makron jorg medic
// ge:keywords gunner icarus
// ge:keywords q2_creatures technician flyer gekk stalker widow fixbot iron-maiden tank
// ge:skill classic render
// ge:test tests/shooters_edge_creature_moves_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include "shooters_edge/classic/creature_moves.hpp"

namespace ge::classic {

namespace q2_creatures {

using Does = CreatureDoes;

inline constexpr CreatureMove kMoves[] = {
    // The berserker's blade up out of its spike, and its club: across from behind, then back
    // as it lands.
    creature_move("models/monsters/berserk/tris.md2", Does::swing, "swipe.blade", 79, 80,
                  {80, {10.4f, 8.2f, 39.4f}}, {80, {12.7f, 22.8f, 58.9f}}),
    creature_move("models/monsters/berserk/tris.md2", Does::swing, "swipe.tail", 89, 90,
                  {89, {17.9f, 17.7f, 14.6f}}, {89, {38.0f, 15.1f, 23.8f}}),
    creature_move("models/monsters/berserk/tris.md2", Does::swing, "swipe.tail", 92, 93,
                  {89, {17.9f, 17.7f, 14.6f}}, {89, {38.0f, 15.1f, 23.8f}}),
    // The gladiator's claw, and the railgun that charges across its mouth. He aims for too few
    // frames
    // for a charge to be seen, so it starts as if a quarter of a second on.
    creature_move("models/monsters/gladiatr/tris.md2", Does::swing, "swipe.blade", 34, 35,
                  {41, {4.9f, 26.1f, 30.4f}}, {41, {3.0f, 29.7f, 51.9f}}),
    creature_move("models/monsters/gladiatr/tris.md2", Does::swing, "swipe.blade", 42, 43,
                  {41, {4.9f, 26.1f, 30.4f}}, {41, {3.0f, 29.7f, 51.9f}}),
    creature_move("models/monsters/gladiatr/tris.md2", Does::gather, "gather.charge", 46, 48,
                  {48, {19.6f, -12.8f, 21.4f}}, {48, {19.5f, -21.7f, 29.3f}}, 1.4f, 0.25f),
    // The trooper's fist.
    creature_move("models/monsters/infantry/tris.md2", Does::swing, "swipe.tail", 203, 204,
                  {203, {11.7f, -20.2f, 30.4f}}, {203, {11.5f, -22.7f, 36.6f}}, 0.5f),
    // The iron maiden's slash, and her launcher as it primes.
    creature_move("models/monsters/bitch/tris.md2", Does::swing, "swipe.claws", 36, 37,
                  {42, {-13.6f, -7.5f, 50.7f}}, {42, {-19.8f, -14.8f, 62.0f}}, 0.8f),
    creature_move("models/monsters/bitch/tris.md2", Does::gather, "gather.forge", 5, 12,
                  {8, {24.4f, 5.4f, 40.1f}}, 0.6f),
    // The super tank's rocket pod (The Reckoning's shielded one too), as it swings up and forward.
    creature_move("models/monsters/boss1/tris.md2", Does::gather, "gather.forge", 23, 26,
                  {26, {31.0f, 30.0f, 112.0f}}, 2.0f),
    creature_move("models/monsters/boss5/tris.md2", Does::gather, "gather.forge", 23, 26,
                  {26, {31.0f, 30.0f, 112.0f}}, 2.0f),
    // The brain's hands, and the arms that whip out of its chest.
    creature_move("models/monsters/brain/tris.md2", Does::swing, "swipe.claws", 59, 60,
                  {60, {4.1f, 9.4f, 44.3f}}, {60, {4.8f, 0.6f, 55.3f}}, 0.8f),
    creature_move("models/monsters/brain/tris.md2", Does::swing, "swipe.claws", 63, 64,
                  {64, {19.7f, -24.9f, 7.1f}}, {64, {22.3f, -38.9f, 5.4f}}, 0.8f),
    creature_move("models/monsters/brain/tris.md2", Does::reach, "tether.tentacle", 76, 82,
                  {77, {6.6f, -0.4f, 13.1f}}, {77, {51.2f, 5.9f, 13.8f}}),
    creature_move("models/monsters/brain/tris.md2", Does::reach, "tether.tentacle", 76, 82,
                  {77, {6.6f, -0.4f, 13.1f}}, {77, {50.1f, -9.1f, 16.4f}}),
    creature_move("models/monsters/brain/tris.md2", Does::reach, "tether.tentacle", 76, 82,
                  {77, {6.6f, -0.4f, 13.1f}}, {77, {50.6f, -5.0f, 19.4f}}),
    // The Reckoning's brain catches him with a tongue out of the open chest.
    creature_move("models/monsters/brain/tris.md2", Does::grip, "tether.lick", 71, 87,
                  {77, {6.6f, -0.4f, 13.1f}}),
    // The mutant's claws, left then right.
    creature_move("models/monsters/mutant/tris.md2", Does::swing, "swipe.claws", 9, 10,
                  {8, {-35.3f, 16.8f, 28.4f}}, {8, {-54.7f, 16.4f, 17.9f}}),
    creature_move("models/monsters/mutant/tris.md2", Does::swing, "swipe.claws", 12, 13,
                  {12, {-8.6f, -14.4f, 61.9f}}, {12, {-17.2f, -23.5f, 68.9f}}),
    // The flyer: its two guns, then its blades, cutting as it passes.
    creature_move("models/monsters/flyer/tris.md2", Does::gather, "gather.forge", 58, 60,
                  {59, {27.8f, 10.2f, 7.5f}}, 0.45f),
    creature_move("models/monsters/flyer/tris.md2", Does::gather, "gather.forge", 58, 60,
                  {59, {23.7f, -13.7f, 1.4f}}, 0.45f),
    creature_move("models/monsters/flyer/tris.md2", Does::swing, "swipe.blade", 79, 95,
                  {85, {-8.6f, 20.3f, 1.6f}}, {85, {26.0f, 19.2f, -7.5f}}, 0.7f),
    creature_move("models/monsters/flyer/tris.md2", Does::swing, "swipe.blade", 79, 95,
                  {85, {-8.1f, -20.5f, 1.5f}}, {85, {26.5f, -18.5f, -7.6f}}, 0.7f),
    // The technician: its gun, the shock between its prongs, its claw.
    creature_move("models/monsters/float/tris.md2", Does::gather, "gather.forge", 31, 33,
                  {40, {28.4f, -1.4f, 12.5f}}, 0.6f),
    creature_move("models/monsters/float/tris.md2", Does::gather, "gather.storm", 72, 77,
                  {80, {44.7f, -0.5f, 14.0f}}, 0.5f),
    creature_move("models/monsters/float/tris.md2", Does::swing, "swipe.claws", 57, 58,
                  {57, {26.9f, 4.0f, 4.2f}}, {57, {44.9f, 2.0f, 2.7f}}, 0.7f),
    // The icarus, the medic, and Ground Zero's on their bodies (skins 2 and 3), whose bolts are
    // green.
    wearing(creature_move("models/monsters/hover/tris.md2", Does::gather, "gather.forge", 197, 199,
                          {197, {22.1f, -14.7f, -13.1f}}, 0.6f),
            0, 2),
    wearing(creature_move("models/monsters/hover/tris.md2", Does::gather, "gather.green", 197, 199,
                          {197, {22.1f, -14.7f, -13.1f}}, 0.35f),
            2),
    wearing(creature_move("models/monsters/medic/tris.md2", Does::gather, "gather.forge", 177, 184,
                          {186, {32.8f, -15.3f, 21.2f}}, {186, {30.4f, -22.8f, 16.1f}}, 0.7f),
            0, 2),
    wearing(creature_move("models/monsters/medic/tris.md2", Does::gather, "gather.green", 177, 184,
                          {186, {32.8f, -15.3f, 21.2f}}, {186, {30.4f, -22.8f, 16.1f}}, 0.4f),
            2),
    // The tank's blaster arm.
    creature_move("models/monsters/tank/tris.md2", Does::gather, "gather.forge", 60, 63,
                  {71, {21.1f, -27.0f, 23.2f}}, 0.8f),
    // The gunner's barrels as they spin up.
    creature_move("models/monsters/gunner/tris.md2", Does::gather, "gather.forge", 131, 135,
                  {140, {34.6f, -9.2f, 27.9f}}, 0.6f),
    // Jorg's great ball gathers before him.
    creature_move("models/monsters/boss3/jorg/tris.md2", Does::gather, "gather.green", 18, 23,
                  {24, {15.1f, -11.4f, 113.1f}}, 1.8f),
    // The Makron: his great ball, his fast gun and his railgun.
    creature_move("models/monsters/boss3/rider/tris.md2", Does::gather, "gather.green", 201, 203,
                  {203, {41.3f, 25.6f, 63.8f}}, 1.5f),
    creature_move("models/monsters/boss3/rider/tris.md2", Does::gather, "gather.forge", 209, 212,
                  {213, {-2.2f, 20.9f, 61.0f}}),
    creature_move("models/monsters/boss3/rider/tris.md2", Does::gather, "gather.charge", 235, 242,
                  {242, {18.8f, -8.7f, 78.6f}}, 1.2f),
    // The gekk: its claws, and the throat it spits from.
    creature_move("models/monsters/gekk/tris.md2", Does::swing, "swipe.claws", 48, 50,
                  {48, {4.9f, -41.6f, 53.4f}}, {48, {9.7f, -55.4f, 54.1f}}),
    creature_move("models/monsters/gekk/tris.md2", Does::swing, "swipe.claws", 63, 65,
                  {64, {17.9f, 36.9f, 6.7f}}, {64, {23.2f, 51.8f, 2.4f}}),
    creature_move("models/monsters/gekk/tris.md2", Does::gather, "gather.venom", 235, 239,
                  {239, {-1.7f, 14.5f, 46.2f}}),
    // The repair bot's long charge.
    creature_move("models/monsters/fixbot/tris.md2", Does::gather, "gather.charge", 4, 19,
                  {5, {21.6f, 2.4f, -7.1f}}, 0.8f),
    // The gladiator with the plasma gun.
    creature_move("models/monsters/gladb/tris.md2", Does::gather, "gather.charge", 46, 47,
                  {47, {1.2f, 8.8f, 26.7f}}, {47, {18.2f, -16.2f, 31.9f}}),
    creature_move("models/monsters/gladb/tris.md2", Does::swing, "swipe.blade", 34, 35,
                  {41, {4.9f, 26.1f, 30.4f}}, {41, {3.0f, 29.7f, 51.9f}}),
    creature_move("models/monsters/gladb/tris.md2", Does::swing, "swipe.blade", 42, 43,
                  {41, {4.9f, 26.1f, 30.4f}}, {41, {3.0f, 29.7f, 51.9f}}),
    // The guards with the disc, the bolt and the beam guns.
    creature_move("models/monsters/soldierh/tris.md2", Does::gather, "gather.charge", 0, 1,
                  {0, {19.1f, -5.3f, 9.5f}}, 0.5f),
    creature_move("models/monsters/soldierh/tris.md2", Does::gather, "gather.charge", 39, 40,
                  {0, {19.1f, -5.3f, 9.5f}}, 0.5f),
    // Ground Zero's iron maiden.
    creature_move("models/monsters/bitch2/tris.md2", Does::swing, "swipe.claws", 36, 37,
                  {42, {-13.6f, -7.5f, 50.7f}}, {42, {-19.8f, -14.8f, 62.0f}}, 0.8f),
    creature_move("models/monsters/bitch2/tris.md2", Does::gather, "gather.forge", 5, 12,
                  {8, {24.4f, 5.4f, 40.1f}}, 0.6f),
    // The stalker's two claws.
    creature_move("models/monsters/stalker/tris.md2", Does::swing, "swipe.claws", 56, 57,
                  {56, {7.4f, 17.4f, 21.2f}}, {56, {30.6f, 20.5f, 40.4f}}),
    creature_move("models/monsters/stalker/tris.md2", Does::swing, "swipe.claws", 62, 63,
                  {63, {29.8f, -2.0f, 11.2f}}, {63, {39.2f, 17.6f, -10.6f}}),
    // The widow's railguns: ahead, to her right and to her left.
    creature_move("models/monsters/blackwidow/tris.md2", Does::gather, "gather.charge", 32, 34,
                  {35, {65.5f, 24.1f, 88.1f}}),
    creature_move("models/monsters/blackwidow/tris.md2", Does::gather, "gather.charge", 41, 43,
                  {44, {68.8f, -11.0f, 88.3f}}),
    creature_move("models/monsters/blackwidow/tris.md2", Does::gather, "gather.charge", 50, 52,
                  {53, {17.1f, 61.6f, 91.2f}}),
    // Her second form: the disruptor, and the heat beam as it warms.
    creature_move("models/monsters/blackwidow2/tris.md2", Does::gather, "gather.charge", 28, 30,
                  {31, {62.5f, -16.0f, 93.5f}}, 1.2f),
    creature_move("models/monsters/blackwidow2/tris.md2", Does::gather, "gather.forge", 35, 38,
                  {39, {69.9f, 21.1f, 89.6f}}, 1.4f),
};

}  // namespace q2_creatures

}  // namespace ge::classic
