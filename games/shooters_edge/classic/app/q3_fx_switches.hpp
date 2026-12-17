// QUAKE III ARENA'S EFFECT SWITCHES: the player's own say over the blood and the pieces of a
// body, as the game's own cvars set them while it is the game loaded (the window's cvar layers
// register them; another game keeps the defaults below, which change nothing).
//
// - `com_blood` 0: no blood where a body is struck, and a body that bursts throws no pieces at
//   all (so nothing drips from them and nothing stains the floor).
// - `cg_gibs` 0: a body that bursts throws its one skull or brain and nothing more.
// - `cg_drawFriend` 0: no mark over the heads of the viewer's team in a team game.
// - `cg_brassTime`: how long a shell thrown by the machinegun lies, in milliseconds (the
//   shotgun's three times as long); 0 or less throws none.
// - `cg_marks` 0: no marks at all, the ones already made unseen too: no bullet holes, scorches
//   or blood on the walls, no stains under a body's pieces, no blob under a figure.
// - `cg_shadows`: 1 the blob under a figure; 0 none; 2 and 3 none either (they ask the renderer
//   for shadows of its own, which the classic picture does not cast).
// - `cg_scorePlums` 0: no score rises over a kill.
// - `cg_noProjectileTrail` 1: no smoke behind a rocket or a grenade.
// - `cg_drawGun` 0: the viewer's own weapon is not drawn; a lightning bolt then starts a little
//   under the eye.
// - `cg_simpleItems` 1: an item lying about (all but a flag) is its icon facing the eye, still.
// - `cg_gunX`, `cg_gunY`, `cg_gunZ` (cheats): the viewer's own weapon moved forward, to the left
//   and up, in units along the view.
//
// ge:summary Quake III Arena's effect switches: blood and a burst body's pieces left out
// ge:keywords q3 com_blood cg_gibs effect-switches q3_fx_switches blood gibs pieces cg_marks
// ge:keywords cg_shadows cg_scoreplums cg_noprojectiletrail shadow-blob plum smoke-trail
// ge:keywords cg_simpleitems simple-items r_znear r_novis r_nocull r_lockpvs r_drawworld r_nocurves
// ge:keywords r_showcluster r_ingamevideo r_mapoverbrightbits r_overbrightbits r_lodcurveerror
// ge:keywords cg_drawgun cg_gunx cg_guny cg_gunz own-weapon-hidden own-weapon-offset
// ge:keywords cg_swingspeed cg_animspeed cg_noplayeranims figure-cheats
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#pragma once

#include <cstdint>

namespace ge::classic {

struct Q3FxSwitches {
  bool blood = true;                              // com_blood
  bool gibs = true;                               // cg_gibs
  bool friend_marks = true;                       // cg_drawFriend
  int32_t shells_ms = 2500;                       // cg_brassTime
  bool marks = true;                              // cg_marks
  int32_t shadows = 1;                            // cg_shadows: the blob at 1 alone
  bool plums = true;                              // cg_scorePlums
  bool no_trails = false;                         // cg_noProjectileTrail
  bool draw_gun = true;                           // cg_drawGun
  bool simple_items = false;                      // cg_simpleItems
  float gun_ahead = 0, gun_left = 0, gun_up = 0;  // cg_gunX, cg_gunY, cg_gunZ
  float swing_rate = 0.3f;                        // cg_swingSpeed: degrees a millisecond
  int32_t anim_speed = 1;                         // cg_animspeed: 0 holds every figure still
  bool no_player_anims = false;                   // cg_noplayeranims: the same
  bool old_rail = true;                           // cg_oldRail: 0 winds rings round a rail
  int32_t rail_core = 6;                          // r_railCoreWidth: the core's reach each side
  bool old_plasma = true;                         // cg_oldPlasma: 0 throws sparks off a ball
  bool old_rocket = true;                         // cg_oldRocket: 0 plays a film in its burst
  bool debug_anim = false;                        // cg_debuganim: each clip a figure starts, said
  bool debug_position = false;                    // cg_debugposition: each figure set afresh, said
  // r_fire_speed: the pace of the maps' flames in either look, 1 as their scripts play them; the
  // scripted pace reads as slow motion, so the game starts faster.
  float flame_pace = 2.5f;
  // The map's picture (the classic look's 46 maps), the cheats first: `r_znear` the near plane in
  // map units; `r_novis` the map's own visibility unread (only the view's edges leave surfaces
  // out; Quake's and Quake II's own `r_novis` set it too, over their 29 and 38 maps, as their
  // `r_nocull`, `r_drawworld` and `r_showtris` set theirs: client/cvar_layers.hpp's
  // add_map_cheats); `r_nocull` the view's edges leave none out; `r_lockpvs` what is in sight kept
  // as it was from where the eye stood when it was set; `r_drawworld 0` the map's own surfaces and
  // sky not drawn (doors, lifts and everything that moves still are); `r_nocurves` no curved patch
  // drawn; `r_showcluster` the eye's cluster and area said each time they change. `r_inGameVideo
  // 0`: a film on a wall holds its first frame.
  float near_units = 4;
  bool no_vis = false, no_cull = false, lock_vis = false, draw_world = true, no_curves = false;
  bool show_cluster = false;
  // `r_showtris` every drawn triangle's edges over the picture, `r_shownormals` each drawn
  // vertex's normal, `r_measureOverdraw` the times the picture's pixels were painted said once a
  // second (brush/app/material_lines.hpp).
  bool show_tris = false, show_normals = false, measure_overdraw = false;
  // `r_showImages`: every picture the map's frame holds laid out as a sheet in its place (1 each
  // in its cell, 2 each by its own size; brush/app/material_sheet.hpp).
  int32_t show_images = 0;
  bool wall_films = true;
  // Read with the next map: `r_mapOverBrightBits` the map's light shifted up as it is read,
  // `r_overBrightBits` the finished frame's (the difference is the light's shift),
  // `r_lodCurveError` how far a curved patch keeps its detail, `r_subdivisions` how far a curved
  // patch's grid may stray from its curve, in map units (finer below the default 4).
  int32_t map_bright_bits = 2, bright_bits = 1;
  float curve_error = 250;
  float subdivisions = 4;
  // `r_vertexLight`: every surface lit by its corners' stored colours, no lightmap, each material
  // drawn as one stage; `r_detailtextures 0`: materials' detail stages dropped. Next map on.
  bool vertex_light = false, detail_stages = true;
  // Models: the light grid's all-round and one-sided light scaled (`r_ambientScale`,
  // `r_directedScale`, cheats), and the level of detail by distance (`r_lodscale`, a cheat) and
  // shifted (`r_lodbias`, the menu's geometric detail). Read every frame.
  float ambient_scale = 0.6f, directed_scale = 1, lod_scale = 5;
  int32_t lod_bias = 0;
};

}  // namespace ge::classic
