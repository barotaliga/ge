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
// - `cg_shadows`: 1 the blob under a figure (left out where the lights throw his own shadow,
//   look::figures_cast); 0 none; 2 no blob, but every figure, weapon, item and
//   piece casts its own shape on the classic picture (bsp/app/cast_shadows.hpp), all but what
//   the eye holds, a shot in flight and what a mover carries; 3 none.
// - `cg_scorePlums` 0: no score rises over a kill.
// - `cg_noProjectileTrail` 1: no smoke behind a rocket or a grenade.
// - `cg_simpleItems` 1: an item lying about (all but a flag) is its icon facing the eye, still.
// The map picture's switches, every game of its generation's, are its base (Gen3MapSwitches).
// (`cg_drawGun` and `cg_gunX`, `cg_gunY`, `cg_gunZ` are the game's spellings of the shared
// `r_viewmodel` and `r_viewmodel_x`, `_y`, `_z`: games/q3/client/q3_cvars_names.cpp.)
//
// ge:summary Quake III Arena's effect switches: blood and a burst body's pieces left out
// ge:keywords q3 com_blood cg_gibs effect-switches q3_fx_switches blood gibs pieces cg_marks
// ge:keywords cg_shadows cg_scoreplums cg_noprojectiletrail shadow-blob plum smoke-trail
// ge:keywords cg_simpleitems simple-items
// ge:keywords cg_swingspeed cg_animspeed cg_noplayeranims figure-cheats
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/classic/gen3_map_switches.hpp"

namespace ge::classic {

struct Q3FxSwitches : Gen3MapSwitches {
  bool blood = true;             // com_blood
  bool gibs = true;              // cg_gibs
  bool friend_marks = true;      // cg_drawFriend
  int32_t shells_ms = 2500;      // cg_brassTime
  bool marks = true;             // cg_marks
  int32_t shadows = 1;           // cg_shadows: the blob at 1, shapes cast at 2
  bool plums = true;             // cg_scorePlums
  bool no_trails = false;        // cg_noProjectileTrail
  bool simple_items = false;     // cg_simpleItems
  float swing_rate = 0.3f;       // cg_swingSpeed: degrees a millisecond
  int32_t anim_speed = 1;        // cg_animspeed: 0 holds every figure still
  bool no_player_anims = false;  // cg_noplayeranims: the same
  bool old_rail = true;          // cg_oldRail: 0 winds rings round a rail
  int32_t rail_core = 6;         // r_railCoreWidth: the core's reach each side
  bool old_plasma = true;        // cg_oldPlasma: 0 throws sparks off a ball
  bool old_rocket = true;        // cg_oldRocket: 0 plays a film in its burst
  bool debug_anim = false;       // cg_debuganim: each clip a figure starts, said
  bool debug_position = false;   // cg_debugposition: each figure set afresh, said
  // r_fire_speed: the pace of the maps' flames in either look, 1 as their scripts play them. A game
  // that wants livelier flames than its original's says so in its own setting (Quake III's does).
  float flame_pace = 1.0f;
};

}  // namespace ge::classic
