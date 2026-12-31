// THE ENEMIES THIS GAME LENDS THE OTHERS (classic remix's `cr_monsters rtcw`): what its module says
// beside its row of the module table (`lends_monsters`), as rtcw_lent.hpp does for its weapons. The
// eleven names profiles/remix_monsters.hpp asks for, each with the figure, the clips, the sounds,
// the weapon and the numbers its own campaign gives it, read from this module's tables where one
// holds them; how each decides is rtcw_lent_minds.hpp's.
//
// WHERE A ROW IS A CHOICE:
//
// - **Health** is what this game's own levels give each one most often (a level says it, whatever
//   the skill, so all four are the same). The super soldier is met once, as a boss with 1300: lent
//   as a map's ordinary heaviest he has the protosoldier's 600.
// - **One weapon in hand** each: the machine pistol, the luger, the scoped rifle, the sten, the
//   automatic rifle, the flamethrower, and the great barrels of the two giants, whose rockets and
//   tesla fire from the same figure.
// - **Frames** are baked at ten a second, so a clip is spread over the tenths it takes here; only
//   the giants' idling is hurried, to stay under what a frame number holds.
// - **The box** is the played games' own, two sizes: a man's (their player's) or a giant's.
//   A blow's reach is measured there from middle to middle, here between the boxes: a body's width
//   (`kRtcwLentBodies`) is added.
// - **A raised shield** is the warrior's fourth attack: a burst that harms nobody, whose worth is
//   that he turns shots from ahead while he is in it.
//
// ge:summary The enemies this game lends the others under classic remix, from its tables
// ge:keywords rtcw rtcw_lent_monsters lent-monsters lends_monsters cr_monsters classic-remix
// ge:keywords soldier officer eliteguard blackguard venom zombie loper protosoldier supersoldier
// ge:skill classic shooter
// ge:test tests/rtcw_lent_monsters_test.cpp
#pragma once

#include "shooters_edge/classic/lent_monsters.hpp"

namespace shooters_edge::server {

inline constexpr float kRtcwLentBodies = 32;

const ge::classic::LentMonsters& rtcw_lent_monsters();

}  // namespace shooters_edge::server
