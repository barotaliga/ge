// Quake III Arena's settings over its map's picture (q3_cvars.hpp): the renderer's cheats that
// show how a frame of the map is made, the films on its walls, and the light and curves read
// with the next map (ge::classic::Q3FxSwitches, which the classic picture reads).
//
// ge:summary Quake III Arena's map picture settings: r_znear, r_novis, r_drawworld, overbright...
// ge:keywords q3 add_q3_map_cvars r_znear r_novis r_nocull r_lockpvs r_drawworld r_nocurves
// ge:keywords r_showcluster r_showtris r_shownormals r_measureoverdraw r_showimages
// ge:keywords r_ingamevideo r_mapoverbrightbits r_overbrightbits r_lodcurveerror
// ge:skill console render
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/q3/client/q3_cvars_internal.hpp"

namespace shooters_edge::client {

void add_q3_map_cvars(con::Cvars& v, ge::classic::Q3FxSwitches& on) {
  struct Switch {
    const char *name, *fallback, *help, *values, *related;
    bool ge::classic::Q3FxSwitches::*field;
    uint32_t flags;
  };
  static constexpr Switch kSwitches[] = {
      {"r_novis", "0", "Ignores what the map says can be seen from where you stand.",
       "0: off (the default); 1: only the view's edges leave walls out", "r_nocull r_lockpvs",
       &ge::classic::Q3FxSwitches::no_vis, con::kCheat},
      {"r_nocull", "0", "Draws walls outside the view's edges too.",
       "0: off (the default); 1: nothing is left out by the view's edges", "r_novis",
       &ge::classic::Q3FxSwitches::no_cull, con::kCheat},
      {"r_lockpvs", "0", "Keeps what can be seen as it was from where you stood when set.",
       "0: off (the default); 1: kept while you walk on", "r_novis r_showcluster",
       &ge::classic::Q3FxSwitches::lock_vis, con::kCheat},
      {"r_drawworld", "1", "Draws the level's walls, floors and sky.",
       "1: drawn (the default); 0: only doors, lifts and what moves", "r_drawentities",
       &ge::classic::Q3FxSwitches::draw_world, con::kCheat},
      {"r_nocurves", "0", "Leaves the level's curved surfaces out.",
       "0: drawn (the default); 1: left out", "r_lodCurveError r_drawworld",
       &ge::classic::Q3FxSwitches::no_curves, con::kCheat},
      {"r_showcluster", "0", "Says which part of the level you stand in each time it changes.",
       "0: off (the default); 1: the cluster and area said", "r_lockpvs",
       &ge::classic::Q3FxSwitches::show_cluster, con::kCheat},
      {"r_showtris", "0", "Draws the edges of every triangle in the picture over it.",
       "0: off (the default); 1: white edges, never hidden by a wall", "r_shownormals",
       &ge::classic::Q3FxSwitches::show_tris, con::kCheat},
      {"r_shownormals", "0",
       "Draws a short line from each corner of what is drawn, the way it faces.",
       "0: off (the default); 1: white lines, never hidden by a wall", "r_showtris",
       &ge::classic::Q3FxSwitches::show_normals, con::kCheat},
      {"r_measureOverdraw", "0",
       "Says once a second how many times each pixel of the picture was painted, on average.",
       "0: off (the default); 1: said in the console", "r_speeds r_showtris",
       &ge::classic::Q3FxSwitches::measure_overdraw, con::kCheat},
      {"r_inGameVideo", "1", "Plays the films on the level's screens.",
       "1: played (the default); 0: each holds its first picture", "cinematic",
       &ge::classic::Q3FxSwitches::wall_films, con::kArchive}};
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

}  // namespace shooters_edge::client
