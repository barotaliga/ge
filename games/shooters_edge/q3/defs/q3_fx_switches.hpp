// QUAKE III ARENA'S EFFECT SWITCHES: the player's own say over the blood and the pieces of a
// body, as the game's own cvars set them while it is the game loaded (the window's cvar layers
// register them; another game keeps the defaults below, which change nothing).
//
// - `com_blood` 0: no blood where a body is struck, and a body that bursts throws no pieces at
//   all (so nothing drips from them and nothing stains the floor).
// - `cg_gibs` 0: a body that bursts throws its one skull or brain and nothing more.
// - `cg_drawFriend` 0: no mark over the heads of the viewer's team in a team game.
//
// ge:summary Quake III Arena's effect switches: blood and a burst body's pieces left out
// ge:keywords q3 com_blood cg_gibs effect-switches q3_fx_switches blood gibs pieces
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#pragma once

namespace ge::classic {

struct Q3FxSwitches {
  bool blood = true;         // com_blood
  bool gibs = true;          // cg_gibs
  bool friend_marks = true;  // cg_drawFriend
};

}  // namespace ge::classic
