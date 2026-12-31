// WHAT QUAKE'S MONSTERS' BODIES DO AS THEY ATTACK (classic/creature_moves.hpp), the mission packs'
// among them: found by the model, so a monster another game borrows brings its own. The frames are
// the ones the campaign's rules play (games/q1/server/rules_*); the spots are read off the models
// posed.
//
// ge:summary What Quake's monsters' bodies do as they attack: frames, claws, hilts, mouths, hands
// ge:keywords q1 monster attack wind-up knight ogre shambler vore zombie chthon scrag fiend
// ge:keywords hell-knight
// ge:keywords q1_creatures scourge gremlin armagon wrath overlord dragon lavaman mummy guardian
// ge:skill classic render
// ge:test tests/shooters_edge_creature_moves_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include "shooters_edge/classic/creature_moves.hpp"

namespace ge::classic {

namespace q1_creatures {

using Does = CreatureDoes;
inline constexpr CreatureSpot kMuzzle{};  // what it holds furthest ahead

inline constexpr CreatureMove kMoves[] = {
    // The knight's sword, standing and running at him.
    creature_move("progs/knight.mdl", Does::swing, "swipe.blade", 21, 23, {23, {19.1f, 9.9f, 9.5f}},
                  {23, {35.3f, 35.0f, -0.5f}}),
    creature_move("progs/knight.mdl", Does::swing, "swipe.blade", 48, 50,
                  {44, {-6.8f, -5.1f, 24.6f}}, {44, {-30.0f, -1.7f, 46.5f}}),
    // The hell knight's: the heat climbs his sword before the fan of fire, and it cuts hot.
    creature_move("progs/hknight.mdl", Does::gather, "gather.forge", 79, 84,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::gather, "gather.forge", 93, 98,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::gather, "gather.forge", 155, 159,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::swing, "swipe.hot", 86, 88,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::swing, "swipe.hot", 116, 119,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::swing, "swipe.hot", 129, 130,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::swing, "swipe.hot", 140, 143,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::swing, "swipe.hot", 148, 152,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    creature_move("progs/hknight.mdl", Does::swing, "swipe.hot", 161, 163,
                  {117, {16.7f, 7.1f, 19.2f}}, {117, {59.5f, 9.5f, 23.6f}}),
    // The ogre's saw, swung and driven down.
    creature_move("progs/ogre.mdl", Does::swing, "swipe.saw", 36, 41, {37, {38.9f, 10.0f, 10.6f}},
                  {37, {78.9f, 21.4f, 15.5f}}),
    creature_move("progs/ogre.mdl", Does::swing, "swipe.saw", 54, 55, {37, {38.9f, 10.0f, 10.6f}},
                  {37, {78.9f, 21.4f, 15.5f}}),
    // The fiend's arms, the left and then the right.
    creature_move("progs/demon.mdl", Does::swing, "swipe.claws", 59, 60,
                  {59, {39.0f, 20.1f, 20.3f}}, {59, {57.1f, 10.7f, 10.5f}}),
    creature_move("progs/demon.mdl", Does::swing, "swipe.claws", 65, 66,
                  {65, {45.9f, -7.9f, 10.1f}}, {65, {66.4f, 3.1f, 9.3f}}),
    // The shambler: both arms down, a swing of each, and the storm between them as he calls it.
    creature_move("progs/shambler.mdl", Does::swing, "swipe.claws", 43, 44,
                  {43, {36.2f, 17.8f, 39.4f}}, {43, {78.1f, 11.6f, 56.4f}}, 1.6f),
    creature_move("progs/shambler.mdl", Does::swing, "swipe.claws", 43, 44,
                  {37, {-3.9f, -46.6f, 49.8f}}, {37, {7.4f, -57.6f, 87.1f}}, 1.6f),
    creature_move("progs/shambler.mdl", Does::swing, "swipe.claws", 52, 53,
                  {37, {-3.9f, -46.6f, 49.8f}}, {37, {7.4f, -57.6f, 87.1f}}, 1.6f),
    creature_move("progs/shambler.mdl", Does::swing, "swipe.claws", 61, 62,
                  {61, {35.6f, 10.2f, 57.5f}}, {61, {79.4f, 2.6f, 71.7f}}, 1.6f),
    creature_move("progs/shambler.mdl", Does::gather, "gather.storm", 65, 69,
                  {70, {-25.8f, 82.9f, 14.7f}}, {70, {-32.0f, -50.7f, 48.7f}}, 1.6f),
    // The vore: dark light drawn between its hands, the pod growing in the raised one.
    creature_move("progs/shalrath.mdl", Does::gather, "gather.void", 0, 7,
                  {7, {30.3f, 11.0f, 6.1f}}, {7, {4.2f, -4.3f, 41.4f}}, 1.3f),
    creature_move("progs/shalrath.mdl", Does::hold, "glob.void", 4, 7, {7, {4.2f, -4.3f, 41.4f}}),
    // The scrag's throat fills before each spit.
    creature_move("progs/wizard.mdl", Does::gather, "gather.venom", 29, 31,
                  {32, {13.8f, 0.2f, 20.4f}}),
    creature_move("progs/wizard.mdl", Does::gather, "gather.venom", 32, 34,
                  {32, {13.8f, 0.2f, 20.4f}}),
    // The enforcer's gun glows as hot as the bolt it is about to throw.
    creature_move("progs/enforcer.mdl", Does::gather, "gather.forge", 31, 35,
                  {35, {24.8f, -11.2f, 14.5f}}, 1.1f, 0.1f),
    // The rottweiler's jaws.
    creature_move("progs/dog.mdl", Does::swing, "swipe.claws", 2, 4, {3, {19.3f, 4.6f, 21.0f}},
                  {3, {23.1f, -0.3f, 25.9f}}, 0.5f),
    // Chthon: the lava runs to the hand he raises, and grows there into what he throws.
    creature_move("progs/boss.mdl", Does::gather, "gather.lava", 57, 64,
                  {63, {31.0f, -136.7f, 386.9f}}, 1.8f),
    creature_move("progs/boss.mdl", Does::hold, "glob.lava", 59, 64,
                  {63, {31.0f, -136.7f, 386.9f}}),
    creature_move("progs/boss.mdl", Does::gather, "gather.lava", 66, 75,
                  {74, {16.3f, 171.6f, 343.1f}}, 1.8f),
    creature_move("progs/boss.mdl", Does::hold, "glob.lava", 69, 75, {74, {16.3f, 171.6f, 343.1f}}),
    // The lava men, the same at their size.
    creature_move("progs/lavaman.mdl", Does::gather, "gather.lava", 57, 64,
                  {63, {13.6f, -60.3f, 127.6f}}, 0.9f),
    creature_move("progs/lavaman.mdl", Does::hold, "glob.lava", 59, 64,
                  {63, {13.6f, -60.3f, 127.6f}}),
    creature_move("progs/lavaman.mdl", Does::gather, "gather.lava", 66, 75,
                  {74, {7.2f, 75.6f, 108.4f}}, 0.9f),
    creature_move("progs/lavaman.mdl", Does::hold, "glob.lava", 69, 75,
                  {74, {7.2f, 75.6f, 108.4f}}),
    // The zombie tears a piece out of itself and holds it until it throws.
    creature_move("progs/zombie.mdl", Does::tear, "splat.flesh", 57, 63,
                  {61, {3.1f, -28.5f, 18.7f}}),
    creature_move("progs/zombie.mdl", Does::hold, "glob.flesh", 57, 63, {61, {3.1f, -28.5f, 18.7f}},
                  0.7f),
    creature_move("progs/zombie.mdl", Does::tear, "splat.flesh", 71, 77,
                  {78, {22.8f, 11.0f, 4.2f}}),
    creature_move("progs/zombie.mdl", Does::hold, "glob.flesh", 71, 77, {78, {22.8f, 11.0f, 4.2f}},
                  0.7f),
    creature_move("progs/zombie.mdl", Does::tear, "splat.flesh", 83, 89,
                  {90, {19.3f, -15.6f, -7.6f}}),
    creature_move("progs/zombie.mdl", Does::hold, "glob.flesh", 83, 89,
                  {90, {19.3f, -15.6f, -7.6f}}, 0.7f),
    // The mummy, the same.
    creature_move("progs/mummy.mdl", Does::tear, "splat.flesh", 57, 63,
                  {61, {3.8f, -34.2f, 27.2f}}),
    creature_move("progs/mummy.mdl", Does::hold, "glob.flesh", 57, 63, {61, {3.8f, -34.2f, 27.2f}},
                  0.7f),
    creature_move("progs/mummy.mdl", Does::tear, "splat.flesh", 71, 77, {78, {27.4f, 13.1f, 9.9f}}),
    creature_move("progs/mummy.mdl", Does::hold, "glob.flesh", 71, 77, {78, {27.4f, 13.1f, 9.9f}},
                  0.7f),
    creature_move("progs/mummy.mdl", Does::tear, "splat.flesh", 83, 89,
                  {90, {23.2f, -18.6f, -4.3f}}),
    creature_move("progs/mummy.mdl", Does::hold, "glob.flesh", 83, 89, {90, {23.2f, -18.6f, -4.3f}},
                  0.7f),
    // The scourge's tail: a sting, not a club.
    creature_move("progs/scor.mdl", Does::swing, "swipe.blade", 25, 26, {25, {10.1f, -0.1f, 23.7f}},
                  {25, {30.8f, -0.1f, 18.4f}}),
    // The gremlin's hands.
    creature_move("progs/grem.mdl", Does::swing, "swipe.claws", 65, 67,
                  {65, {-3.5f, -15.7f, 22.0f}}, {65, {8.9f, -34.7f, 31.7f}}, 0.7f),
    creature_move("progs/grem.mdl", Does::swing, "swipe.claws", 130, 131,
                  {65, {-3.5f, -15.7f, 22.0f}}, {65, {8.9f, -34.7f, 31.7f}}, 0.7f),
    // Armagon's two arms charge.
    creature_move("progs/armabody.mdl", Does::gather, "gather.forge", 52, 59,
                  {56, {3.6f, -7.4f, 67.3f}}),
    creature_move("progs/armabody.mdl", Does::gather, "gather.forge", 52, 59,
                  {56, {3.6f, 7.6f, 67.3f}}),
    // The phantom swordsman.
    creature_move("progs/sword.mdl", Does::swing, "swipe.blade", 14, 16, {16, {4.4f, -2.1f, 7.7f}},
                  {16, {65.1f, -3.0f, -34.0f}}),
    // The wrath: dark light in its palms, then the missile.
    creature_move("progs/wrath.mdl", Does::gather, "gather.void", 13, 22,
                  {22, {40.7f, 34.9f, 17.9f}}),
    creature_move("progs/wrath.mdl", Does::gather, "gather.void", 13, 22,
                  {22, {41.6f, -33.2f, 17.9f}}),
    creature_move("progs/wrath.mdl", Does::gather, "gather.void", 27, 31,
                  {22, {41.6f, -33.2f, 17.9f}}),
    creature_move("progs/wrath.mdl", Does::gather, "gather.void", 40, 45,
                  {22, {40.7f, 34.9f, 17.9f}}),
    // The overlord's maces, and what he throws.
    creature_move("progs/s_wrath.mdl", Does::swing, "swipe.blade", 21, 23,
                  {19, {47.6f, 14.0f, 7.5f}}, {19, {72.5f, 13.4f, 9.9f}}),
    creature_move("progs/s_wrath.mdl", Does::swing, "swipe.blade", 21, 23,
                  {19, {-22.6f, -15.2f, 63.6f}}, {19, {-6.9f, 6.5f, 64.6f}}),
    creature_move("progs/s_wrath.mdl", Does::swing, "swipe.blade", 32, 34,
                  {31, {-17.2f, 27.7f, 57.8f}}, {31, {-22.0f, 18.6f, 81.7f}}),
    creature_move("progs/s_wrath.mdl", Does::swing, "swipe.blade", 32, 34,
                  {31, {14.3f, -45.6f, 7.0f}}, {31, {16.1f, -70.2f, 14.8f}}),
    creature_move("progs/s_wrath.mdl", Does::swing, "swipe.blade", 44, 47,
                  {43, {-7.5f, 36.9f, 54.4f}}, {43, {-11.1f, 33.4f, 79.7f}}),
    creature_move("progs/s_wrath.mdl", Does::swing, "swipe.blade", 49, 52,
                  {43, {-17.8f, -41.0f, 28.0f}}, {43, {-10.5f, -37.6f, 51.9f}}),
    creature_move("progs/s_wrath.mdl", Does::gather, "gather.void", 54, 58,
                  {56, {-16.6f, 43.2f, 54.4f}}, {56, {-16.6f, -46.7f, 52.4f}}, 1.4f),
    // The dragon's throat, and its tail.
    creature_move("progs/dragon.mdl", Does::gather, "gather.lava", 37, 43,
                  {43, {94.9f, -0.5f, 15.7f}}, 1.8f),
    creature_move("progs/dragon.mdl", Does::swing, "swipe.tail", 31, 32,
                  {27, {51.1f, 1.4f, -54.5f}}, {27, {72.4f, 2.4f, -57.5f}}),
    // The eel swims on as it charges: only its skin, brighter frame by frame, tells of it.
    wearing(creature_move("progs/eel2.mdl", Does::gather, "gather.storm", 1, 5, kMuzzle), 1),
    // The guardians of the temples: the spear's head before it fires.
    creature_move("progs/morph_az.mdl", Does::gather, "gather.charge", 65, 70, kMuzzle),
    creature_move("progs/morph_az.mdl", Does::gather, "gather.charge", 76, 84, kMuzzle),
    creature_move("progs/morph_eg.mdl", Does::gather, "gather.charge", 65, 70, kMuzzle),
    creature_move("progs/morph_eg.mdl", Does::gather, "gather.charge", 76, 84, kMuzzle),
    creature_move("progs/morph_gr.mdl", Does::gather, "gather.charge", 65, 70, kMuzzle),
    creature_move("progs/morph_gr.mdl", Does::gather, "gather.charge", 76, 84, kMuzzle),
};

}  // namespace q1_creatures

}  // namespace ge::classic
