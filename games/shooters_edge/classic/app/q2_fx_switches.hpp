// QUAKE II'S EFFECT SWITCHES: the player's own say over a few of the game's effects and how its
// picture is drawn while it is the game loaded (the window's cvar layers register them; another
// game keeps the defaults below, which change nothing).
//
// - `cl_muzzleflashes` 0: no fire drawn at another player's or a monster's gun (the light stays).
// - `cl_footsteps` 0: no footstep heard (1 and 2 the same: the game's own four steps).
// - `s_ambient`, the loops an entity carries that are heard: 0 none, 1 all, 2 only those of an
//   entity with a model (a speaker on its own is silent), 3 only the listener's own.
// - `al_merge_looping`: the entities carrying one looped sound heard as one voice
//   (q2_loop_merge.hpp): 0 never, 1 while the output is plain stereo (the default), 2 always.
// - THE PICTURE AS THE GAME DRAWS IT (no setting; Quake II's module sets them as it loads): the
//   classic look's specks grown with depth (`part_scale`; another game's 0) and round (`part_shape`
//   0; -1 the engine's capsule; the modern look flies the engine's own), the models' light counted
//   twice
//   (`double_light`), the other players leaning the game's own way (`roll_hack`), a flash's
//   edge on the walls soft (`dlight_falloff` 1; -1 the renderer's own).
//
// ge:summary Quake II's effect switches: muzzle flashes, footsteps, loops, its picture
// ge:keywords q2 cl_muzzleflashes cl_footsteps s_ambient effect-switches q2_fx_switches
// ge:keywords part_scale al_merge_looping
// ge:skill classic shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

namespace ge::classic {

struct Q2FxSwitches {         // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
  bool muzzle_models = true;  // cl_muzzleflashes
  int footsteps = 1;          // cl_footsteps
  int ambient = 1;            // s_ambient
  int merge_looping = 1;  // al_merge_looping: 0 never, 1 in plain stereo, 2 always (q2_loop_merge)
  bool plain_stereo = true;   // not a setting: the output's (false while s_hrtf 2 gives two ears)
  double part_scale = 0;      // the classic look's specks grown with depth (0: as made)
  int part_shape = -1;        // the specks' shape (-1: the engine's own)
  bool double_light = false;  // the models' light counted twice
  bool roll_hack = false;     // the other players lean the game's own way
  int dlight_falloff = -1;    // a flash's edge: 1 soft, 0 hard (-1: the renderer's own)
};

}  // namespace ge::classic
