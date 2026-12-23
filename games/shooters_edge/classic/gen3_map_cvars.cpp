// The third generation's map picture settings (gen3_map_switches.hpp): the renderer's cheats that
// show how a frame of the map is made, the films on its walls, and the light and curves read with
// the next map.
//
// ge:summary The third generation's map picture settings registered: r_novis, r_nocurves and on
// ge:keywords gen3 add_gen3_map_cvars r_znear r_novis r_nocull r_lockpvs r_drawworld r_nocurves
// ge:keywords r_showcluster r_showtris r_shownormals r_measureoverdraw r_showimages
// ge:keywords r_drawsun add_gen3_sun_cvar
// ge:keywords r_ingamevideo r_mapoverbrightbits r_overbrightbits r_lodcurveerror r_intensity
// ge:skill console render
// ge:test tests/classic_gen3_map_switches_test.cpp
#include "console/cvar.hpp"
#include "shooters_edge/classic/gen3_map_switches.hpp"

namespace ge::classic {

namespace con = ge::console;

void add_gen3_map_cvars(con::Cvars& v, Gen3MapSwitches& on) {
  struct Switch {
    const char *name, *fallback, *help, *values, *related;
    bool Gen3MapSwitches::*field;
    uint32_t flags;
  };
  static constexpr Switch kSwitches[] = {
      {"r_novis", "0", "Ignores what the map says can be seen from where you stand.",
       "0: off (the default); 1: only the view's edges leave walls out", "r_nocull r_lockpvs",
       &Gen3MapSwitches::no_vis, con::kCheat},
      {"r_nocull", "0", "Draws walls outside the view's edges too.",
       "0: off (the default); 1: nothing is left out by the view's edges", "r_novis",
       &Gen3MapSwitches::no_cull, con::kCheat},
      {"r_lockpvs", "0", "Keeps what can be seen as it was from where you stood when set.",
       "0: off (the default); 1: kept while you walk on", "r_novis r_showcluster",
       &Gen3MapSwitches::lock_vis, con::kCheat},
      {"r_drawworld", "1", "Draws the level's walls, floors and sky.",
       "1: drawn (the default); 0: only doors, lifts and what moves", "r_drawentities",
       &Gen3MapSwitches::draw_world, con::kCheat},
      {"r_nocurves", "0", "Leaves the level's curved surfaces out.",
       "0: drawn (the default); 1: left out", "r_lodCurveError r_drawworld",
       &Gen3MapSwitches::no_curves, con::kCheat},
      {"r_showcluster", "0", "Says which part of the level you stand in each time it changes.",
       "0: off (the default); 1: the cluster and area said", "r_lockpvs",
       &Gen3MapSwitches::show_cluster, con::kCheat},
      {"r_showtris", "0", "Draws the edges of every triangle in the picture over it.",
       "0: off (the default); 1: white edges, never hidden by a wall", "r_shownormals",
       &Gen3MapSwitches::show_tris, con::kCheat},
      {"r_shownormals", "0",
       "Draws a short line from each corner of what is drawn, the way it faces.",
       "0: off (the default); 1: white lines, never hidden by a wall", "r_showtris",
       &Gen3MapSwitches::show_normals, con::kCheat},
      {"r_measureOverdraw", "0",
       "Says once a second how many times each pixel of the picture was painted, on average.",
       "0: off (the default); 1: said in the console", "r_speeds r_showtris",
       &Gen3MapSwitches::measure_overdraw, con::kCheat},
      {"r_inGameVideo", "1", "Plays the films on the level's screens.",
       "1: played (the default); 0: each holds its first picture", "cinematic",
       &Gen3MapSwitches::wall_films, con::kArchive}};
  for (const Switch& s : kSwitches) {
    v.bind({.name = s.name,
            .fallback = s.fallback,
            .flags = s.flags,
            .help = s.help,
            .values = s.values,
            .related = s.related},
           &(on.*s.field));
  }
  v.bind({.name = "r_showImages",
          .fallback = "0",
          .help = "Shows every picture the level's frame has loaded, laid out as a sheet in place "
                  "of the view.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: off (the default); 1: each in a cell of the same size; 2: each by its "
                    "own size",
          .related = "r_showtris"},
         &on.show_images);
  v.bind({.name = "r_znear",
          .fallback = "4",
          .flags = con::kCheat,
          .help = "How close to your eye the view starts, in units.",
          .min = 0.001,
          .max = 200,
          .values = "4: the default; 0.001..200: walls nearer than that are cut away",
          .related = "cg_fov"},
         &on.near_units);
  v.bind({.name = "r_mapOverBrightBits",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "How far the level's light is brightened as it is read, from the next map on.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 4,
          .values = "2: the default; each step doubles it, past what r_overBrightBits takes",
          .related = "r_overBrightBits r_gamma"},
         &on.map_bright_bits);
  v.bind({.name = "r_overBrightBits",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "How far the whole picture is brightened past white, from the next map on.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: the default; 0: none; 2: twice as far",
          .related = "r_mapOverBrightBits r_gamma"},
         &on.bright_bits);
  v.bind({.name = "r_lodCurveError",
          .fallback = "250",
          .flags = con::kCheat,
          .help = "How far away a curved surface keeps its fine detail, from the next map on.",
          .min = -1,
          .max = 10000,
          .values = "250: the default; more keeps detail farther; below 0 the coarsest always",
          .related = "r_nocurves"},
         &on.curve_error);
  v.bind({.name = "r_vertexLight",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Lights the level's walls by their corners only, without their light maps, "
                  "from the next map on.",
          .kind = con::CvarKind::boolean,
          .values = "0: light maps (the default); 1: corners only, each surface one picture",
          .related = "r_detailtextures r_mapOverBrightBits"},
         &on.vertex_light);
  v.bind({.name = "r_detailtextures",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Draws the fine detail layered over some walls up close, from the next map on.",
          .kind = con::CvarKind::boolean,
          .values = "1: drawn (the default); 0: left out",
          .related = "r_vertexLight r_picmip"},
         &on.detail_stages);
  v.bind({.name = "r_ambientScale",
          .fallback = "0.6",
          .flags = con::kCheat,
          .help = "How much of the level's light from all round lights players and items.",
          .min = 0,
          .max = 10,
          .values = "0.6: the default; 0: none, models lit from one side alone",
          .related = "r_directedScale"},
         &on.ambient_scale);
  v.bind({.name = "r_directedScale",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "How much of the level's light from one side lights players and items.",
          .min = 0,
          .max = 10,
          .values = "1: the default; 0: lit evenly from all round",
          .related = "r_ambientScale"},
         &on.directed_scale);
  v.bind({.name = "r_lodbias",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Draws players and items that many steps coarser than their distance asks.",
          .kind = con::CvarKind::integer,
          .min = -2,
          .max = 2,
          .values = "0: as far as they stand (the default); 1 or 2: coarser; below 0: finer",
          .related = "r_lodscale"},
         &on.lod_bias);
  v.bind({.name = "r_lodscale",
          .fallback = "5",
          .flags = con::kCheat,
          .help = "How fast players and items lose detail with distance.",
          .min = 0,
          .max = 20,
          .values = "5: the default; higher keeps detail farther, 0 the coarsest always",
          .related = "r_lodbias"},
         &on.lod_scale);
  v.bind({.name = "r_subdivisions",
          .fallback = "4",
          .flags = con::kArchive,
          .help = "How finely the level's curved surfaces are cut, from the next map on.",
          .min = 1,
          .max = 64,
          .values = "4: the default; lower cuts finer and smoother, higher coarser (1..64 units "
                    "from the curve)",
          .related = "r_lodCurveError r_nocurves"},
         &on.subdivisions);
}

void add_gen3_sun_cvar(con::Cvars& v, Gen3MapSwitches& on) {
  v.bind({.name = "r_drawSun",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Draws the sun or the moon in the level's sky.",
          .kind = con::CvarKind::boolean,
          .values = "1: drawn (the default); 0: left out",
          .related = "r_drawworld"},
         &on.draw_sun);
}

void bind_gen3_texture_light(con::Cvars& v, double& light_intensity) {
  v.add({.name = "r_intensity",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "How bright the walls' textures are: their colours times this.",
         .min = 1,
         .max = 2.5,
         .values = "1..2.5: 1 the default, as the textures were painted",
         .related = "r_gamma"});
  v.on_change("r_intensity", [p = &light_intensity](const con::Cvar& cv) { *p = 2 * cv.number; });
}

}  // namespace ge::classic
