// Quake II's effect switches as settings (q2_cvars.hpp): each switch of
// shooters_edge/classic/app/q2_fx_switches.hpp a cvar bound to it.
//
// ge:summary Quake II's effect switches as cvars: particles, dynamic lights, the effects' hacks
// ge:keywords q2 game-cvars add_q2_fx_cvars cl_disable_particles cl_dlight_hacks fx-switches
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/q2/client/q2_cvars_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q2_cvars;

namespace detail::q2_cvars {

// Quake II's effect switches (shooters_edge/classic/app/q2_fx_switches.hpp) on `v`, bound to `x`.
void add_q2_fx_cvars(con::Cvars& v, ge::classic::Q2FxSwitches& x) {
  v.bind({.name = "cl_disable_particles",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Which specks are left out, as a sum.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 63,
          .values = "0: none (the default); add 1 a grenade's explosion, 2 a grenade's trail, 4 a "
                    "rocket's explosion, 8 a rocket's trail, 16 blood, 32 a blaster bolt's trail"},
         &x.no_particles);
  v.bind({.name = "cl_disable_explosions",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Which explosions' balls of fire are left out, as a sum (their light stays).",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "0: none (the default); add 1 a grenade's, 2 a rocket's"},
         &x.no_explosions);
  v.bind({.name = "cl_dlight_hacks",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Changes to the lights the shots and explosions give, as a sum.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 7,
          .values = "0: none (the default); add 2 for explosions lighting half as far, 4 for no "
                    "light from a machine gun's or a chain gun's flash",
          .related = "cl_muzzlelight_time gl_dlight_falloff"},
         &x.light_hacks);
  v.bind({.name = "cl_muzzlelight_time",
          .fallback = "16",
          .flags = con::kArchive,
          .help = "How long a gun's flash lights the room, in milliseconds.",
          .min = 0,
          .max = 1000,
          .values = "16: the default; 0: no light; 1..1000: that long, the light fading over it",
          .related = "cl_muzzleflashes cl_dlight_hacks"},
         &x.muzzle_light_ms);
  v.bind({.name = "cl_muzzleflashes",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether fire shows at the guns of other players and monsters as they shoot.",
          .kind = con::CvarKind::boolean,
          .values = "1: it shows (the default); 0: only their light",
          .related = "cl_muzzlelight_time"},
         &x.muzzle_models);
  v.bind({.name = "cl_footsteps",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether you hear the players' footsteps.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: you do (the default); 0: none; 2: the same as 1, the game's own four "
                    "steps",
          .related = "g_footsteps"},
         &x.footsteps);
  v.bind({.name = "s_ambient",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Which of the sounds that go round and round as things move are heard.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "1: all of them (the default); 0: none; 2: only those of a thing you can "
                    "see; 3: only your own",
          .related = "al_merge_looping"},
         &x.ambient);
  v.bind({.name = "al_merge_looping",
          .fallback = "1",
          .help = "Whether many things making the same looping sound are heard as one sound, so "
                  "they are not louder together than the game meant.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: merged, except with headphone sound (the default); 0: each heard on its "
                    "own; 2: always merged",
          .related = "s_ambient"},
         &x.merge_looping);
  v.bind({.name = "cl_railtrail_type",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "How a railgun's shot is drawn.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: the game's own trail of specks (the default); 1: a beam; 2: a beam with a "
                    "line spiralling round it"},
         &x.rail_type);
  v.bind({.name = "cl_railtrail_time",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Seconds a railgun's beam takes to fade.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 10,
          .values = "0..10: seconds (1 the default)"},
         &x.rail_time);
  v.bind({.name = "cl_railcore_color",
          .fallback = "red",
          .flags = con::kArchive,
          .help = "The colour of a railgun's beam.",
          .kind = con::CvarKind::text,
          .values = "a colour's name (red the default; black, green, yellow, blue, cyan, "
                    "magenta, white) or #rgb or #rrggbb"},
         &x.core_colour);
  v.bind({.name = "cl_railcore_width",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "How wide a railgun's beam is.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 64,
          .values = "0..64: the game's units (2 the default)"},
         &x.core_width);
  v.bind({.name = "cl_railspiral_color",
          .fallback = "blue",
          .flags = con::kArchive,
          .help = "The colour of the line spiralling round a railgun's beam.",
          .kind = con::CvarKind::text,
          .values = "a colour's name (blue the default; black, red, green, yellow, cyan, "
                    "magenta, white) or #rgb or #rrggbb"},
         &x.spiral_colour);
  v.bind({.name = "cl_railspiral_radius",
          .fallback = "3",
          .flags = con::kArchive,
          .help = "How far the spiralling line keeps from a railgun's beam.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 64,
          .values = "0..64: the game's units (3 the default)"},
         &x.spiral_radius);
  v.bind({.name = "cl_hit_markers",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "What shows when your shot hurts someone, on servers that tell.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "2: a red mark at the centre and a sound (the default); 1: the mark alone; "
                    "0: nothing",
          .related = "scr_hit_marker_time"},
         &x.hit_markers);
  v.bind({.name = "scr_hit_marker_time",
          .fallback = "500",
          .flags = con::kArchive,
          .help = "Milliseconds the hit mark takes to fade.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 10000,
          .values = "500: the default; 0: no mark; 1..10000: that many milliseconds",
          .related = "cl_hit_markers"},
         &x.hit_marker_ms);
  // The picture's switches: none saved in the config, as the game keeps them.
  v.bind({.name = "gl_partscale",
          .fallback = "2",
          .help = "How big the specks are; the far ones are drawn larger, so they still show.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 100,
          .values = "2: the default; a number: that size, twice the default at 4",
          .related = "gl_partshape gl_partstyle"},
         &x.part_scale);
  v.bind({.name = "gl_partstyle",
          .fallback = "0",
          .help = "How the specks lie over what is behind them.",
          .kind = con::CvarKind::boolean,
          .values = "0: laid over it (the default); 1: added to it, so they glow",
          .related = "gl_partscale gl_partshape"},
         &x.additive_parts);
  v.bind({.name = "gl_partshape",
          .fallback = "0",
          .help = "The specks' shape.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: a soft round dot (the default); 1: a hard square; 2: a sharp round dot",
          .related = "gl_partscale gl_partstyle"},
         &x.part_shape);
  v.bind({.name = "gl_beamstyle",
          .fallback = "0",
          .help = "How the lasers and the railgun's beam are drawn.",
          .kind = con::CvarKind::boolean,
          .values = "0: a soft glowing strip (the default); 1: a plain solid tube",
          .related = "r_beams"},
         &x.round_beams);
  v.bind({.name = "gl_drawsky",
          .fallback = "1",
          .help = "Whether the sky is drawn.",
          .kind = con::CvarKind::boolean,
          .values = "1: the sky (the default); 0: solid black",
          .related = "r_skyname"},
         &x.draw_sky);
  v.bind({.name = "gl_bilerp_skies",
          .fallback = "1",
          .help = "Whether the sky is smoothed.",
          .kind = con::CvarKind::boolean,
          .values = "1: smoothed (the default); 0: sharp pixels"},
         &x.smooth_sky);
  v.bind({.name = "gl_saturation",
          .fallback = "1",
          .help = "How much colour the walls and floors keep.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 1,
          .values = "1: as painted (the default); 0..1: that share of it; 0: grey",
          .related = "gl_coloredlightmaps"},
         &x.saturation);
  v.bind({.name = "gl_invert",
          .fallback = "0",
          .help = "Whether the walls and floors are drawn as a negative.",
          .kind = con::CvarKind::boolean,
          .values = "0: as painted (the default); 1: their colours inverted",
          .related = "gl_saturation"},
         &x.invert);
  v.bind({.name = "gl_waterwarp",
          .fallback = "0",
          .help = "Whether the view ripples while you are under water, slime or lava.",
          .kind = con::CvarKind::boolean,
          .values = "0: still (the default); 1: it ripples",
          .related = "r_waterwarp"},
         &x.water_warp);
  v.bind({.name = "gl_fog",
          .fallback = "1",
          .help = "Whether fog is drawn.",
          .kind = con::CvarKind::boolean,
          .values = "1: the fog the map or the fog command sets (the default); 0: none at all",
          .related = "r_fog"},
         &x.fog);
  // The light on the walls and the models.
  for (const auto& [name, help, field] :
       {std::tuple{"gl_modulate_world", "How bright the walls' light is, times r_modulate.",
                   &x.modulate_world},
        std::tuple{"gl_modulate_entities",
                   "How bright the light on the players, monsters and items is, times r_modulate.",
                   &x.modulate_entities}})
    v.bind({.name = name,
            .fallback = "1",
            .help = help,
            .kind = con::CvarKind::number,
            .min = 0,
            .max = 1000000,
            .values = "1: the default; a number: that many times as bright"},
           field);
  v.bind({.name = "gl_doublelight_entities",
          .fallback = "1",
          .help = "Whether the players, monsters and items take r_modulate's light twice.",
          .kind = con::CvarKind::boolean,
          .values = "1: twice, as the game always drew them (the default); 0: once"},
         &x.double_light);
  v.bind({.name = "gl_dotshading",
          .fallback = "1",
          .help = "Whether the players, monsters and items are shaded brighter on one side.",
          .kind = con::CvarKind::boolean,
          .values = "1: shaded (the default); 0: lit evenly all round",
          .related = "gl_shadows"},
         &x.dot_shading);
  v.bind({.name = "gl_coloredlightmaps",
          .fallback = "1",
          .help = "How much colour the walls' light keeps.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 1,
          .values = "1: its colours (the default); 0..1: that share; 0: white light",
          .related = "gl_saturation"},
         &x.lightmap_saturation);
  v.bind({.name = "cl_lerp_lightstyles",
          .fallback = "0",
          .help = "Whether flickering and pulsing lights change smoothly.",
          .kind = con::CvarKind::boolean,
          .values = "0: in steps, ten a second (the default); 1: smoothly"},
         &x.lerp_styles);
  v.bind({.name = "cl_rollhack",
          .fallback = "1",
          .help = "Which way the other players lean as they run sideways.",
          .kind = con::CvarKind::boolean,
          .values = "1: away from the way they move, as the game always drew it (the default); "
                    "0: into it",
          .related = "run_roll"},
         &x.roll_hack);
  v.bind({.name = "gl_dlight_falloff",
          .fallback = "1",
          .help = "Whether the edge of a flash's or a rocket's light on the walls is soft.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1,
          .values = "1: it fades out (the default); 0: a hard edge",
          .related = "r_dynamic"},
         &x.dlight_falloff);
  v.bind({.name = "cl_smooth_explosions",
          .fallback = "1",
          .help = "Whether explosions fade smoothly, or move on frame by frame, ten a second.",
          .kind = con::CvarKind::boolean,
          .values = "1: smoothly (the default); 0: frame by frame",
          .related = "r_explosions"},
         &x.smooth_explosions);
}

}  // namespace detail::q2_cvars

}  // namespace shooters_edge::client
