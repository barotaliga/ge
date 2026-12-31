// THE THIRD GENERATION'S MAP PICTURE SWITCHES: the renderer's settings over a 46 or 47 map as the
// player sets them, the same names in every game on that technology. A game's picture settings hold
// a `Gen3MapSwitches` (classic/app/look.hpp's `q3fx` is one); `add_gen3_map_cvars` registers the
// names over it while the game is loaded, at the defaults its fields have. The classic picture
// reads it each frame, or with the next map where a field says so.
//
// ge:summary The third generation's map picture settings: sight, curves, light bits, model detail
// ge:keywords gen3 map-switches add_gen3_map_cvars bind_gen3_texture_light r_znear r_novis r_nocull
// ge:keywords r_lockpvs r_drawworld r_nocurves r_showcluster r_showtris r_shownormals r_showimages
// ge:keywords r_measureoverdraw r_ingamevideo r_mapoverbrightbits r_overbrightbits
// ge:keywords r_lodcurveerror r_subdivisions r_vertexlight r_detailtextures r_lodbias r_lodscale
// ge:keywords r_intensity r_drawsun add_gen3_sun_cvar sun moon
// ge:skill classic console render
// ge:test tests/classic_gen3_map_switches_test.cpp
#pragma once

#include <cstdint>

namespace ge::console {
class Cvars;
}

namespace ge::classic {

struct Gen3MapSwitches {
  // The map's picture (the classic look's 46 maps), the cheats first: `r_znear` the near plane in
  // map units; `r_novis` the map's own visibility unread (only the view's edges leave surfaces
  // out; Quake's and Quake II's own `r_novis` set it too, over their 29 and 38 maps, as their
  // `r_nocull`, `r_drawworld` and `r_showtris` set theirs: client/window/cvar_layers.hpp's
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
  // second (bsp/app/material_lines.hpp).
  bool show_tris = false, show_normals = false, measure_overdraw = false;
  // `r_showImages`: every picture the map's frame holds laid out as a sheet in its place (1 each
  // in its cell, 2 each by its own size; bsp/app/material_sheet.hpp).
  int32_t show_images = 0;
  bool wall_films = true;
  // `r_drawSun 0`: the sun or moon a sky's material names a picture for left out.
  bool draw_sun = true;
  // Read with the next map: `r_mapOverBrightBits` the map's light shifted up as it is read,
  // `r_overBrightBits` the finished frame's (the difference is the light's shift),
  // `r_lodCurveError` how far a curved patch keeps its detail, `r_subdivisions` how far a curved
  // patch's grid may stray from its curve, in map units (finer below the default 4).
  int32_t map_bright_bits = 2, bright_bits = 1;
  // The classic picture's materials brightened as they are read (MaterialLook::picture_gamma), for
  // a game whose brightness setting works on its pictures and not on the display; 1 leaves them.
  float picture_gamma = 1;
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

void add_gen3_map_cvars(ge::console::Cvars& v, Gen3MapSwitches& on);
// `r_drawSun`, for a game whose skies name a sun's or a moon's picture; no setting in one whose
// skies cannot (Quake III Arena's).
void add_gen3_sun_cvar(ge::console::Cvars& v, Gen3MapSwitches& on);

// `r_intensity`, the walls' brightness, over our light on them (`light_intensity`): the games
// multiply their pictures' colours, ours the light they are lit by, which shows the same; their 1
// is the light as the maps were lit, our 2. `light_intensity` must outlive the setting.
void bind_gen3_texture_light(ge::console::Cvars& v, double& light_intensity);

}  // namespace ge::classic
