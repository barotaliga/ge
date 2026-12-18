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
// - The hit markers, on the damage the server reports the player dealt: `cl_hit_markers` 0 none,
//   1 the pack's `marker` picture in red at the screen's centre, 2 the picture and
//   `weapons/marker.wav`; the picture fades over `scr_hit_marker_time` ms (500) by the square of
//   the time gone (`q2_hit_marker_alpha`), a new hit starting it over.
// - THE PICTURE AS THE GAME DRAWS IT (no setting; Quake II's module sets them as it loads): the
//   specks grown with depth (`part_scale`, `q2_speck_scale`; another game's 0: as made) and round
//   (`part_shape` 0; -1 the engine's capsule), the models' light counted twice
//   (`double_light`), the other players leaning the game's own way (`roll_hack`), a flash's
//   edge on the walls soft (`dlight_falloff` 1; -1 the renderer's own).
//
// ge:summary Quake II's effect switches: muzzle flashes, footsteps, loops, hit marks, its picture
// ge:keywords q2 cl_muzzleflashes cl_footsteps s_ambient effect-switches q2_fx_switches
// ge:keywords cl_hit_markers scr_hit_marker_time hit-marker q2_hit_marker_alpha q2_speck_scale
// ge:keywords al_merge_looping
// ge:skill classic shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

namespace ge::classic {

struct Q2FxSwitches {         // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
  bool muzzle_models = true;  // cl_muzzleflashes
  int footsteps = 1;          // cl_footsteps
  int ambient = 1;            // s_ambient
  int merge_looping = 1;  // al_merge_looping: 0 never, 1 in plain stereo, 2 always (q2_loop_merge)
  bool plain_stereo = true;    // not a setting: the output's (false while s_hrtf 2 gives two ears)
  int hit_markers = 2;         // cl_hit_markers
  double hit_marker_ms = 500;  // scr_hit_marker_time
  double part_scale = 0;       // the specks grown with depth (0: each speck its own size)
  int part_shape = -1;         // the specks' shape (-1: the engine's own)
  bool double_light = false;   // the models' light counted twice
  bool roll_hack = false;      // the other players lean the game's own way
  int dlight_falloff = -1;     // a flash's edge: 1 soft, 0 hard (-1: the renderer's own)
};

// The share of a speck's own size `depth_units` in front of the eye: 1 at the default
// 2 within 20 units, past them 1 and 0.004 a unit of the whole depth (5 at 1000 units), times
// `part_scale` / 2; 1 with it 0 (another game's: the speck as made).
inline double q2_speck_scale(const Q2FxSwitches& s, double depth_units) {
  if (s.part_scale <= 0) return 1;
  const double grown = depth_units > 20 ? 1 + 0.004 * depth_units : 1;
  return grown * s.part_scale / 2;
}

// The hit marker's opacity `age_s` after the last hit: 1 at the hit, 1 - f*f with f the share of
// `scr_hit_marker_time` gone, 0 past it (or with the markers off).
inline float q2_hit_marker_alpha(const Q2FxSwitches& s, double age_s) {
  if (s.hit_markers <= 0 || s.hit_marker_ms <= 0 || age_s < 0) return 0;
  const double f = age_s * 1000 / s.hit_marker_ms;
  return f > 1 ? 0.0f : static_cast<float>(1 - f * f);
}

}  // namespace ge::classic
