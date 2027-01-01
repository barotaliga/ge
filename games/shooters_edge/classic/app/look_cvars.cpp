// The classic look's settings (look.hpp): add_cvars registers the picture's r_ cvars over a
// Picture with a game's defaults, the look, the lights, the textures' filters; its second half
// (look_cvars_world.cpp) the world's and the players'.
//
// ge:summary The classic look's settings: vid_classic, the lights, the textures' filters, bound
// ge:summary with a game's defaults
// ge:keywords look vid_classic r_fx_lights r_fx_glow r_bloom_strength scr_centertime r_modulate
// ge:keywords r_anisotropy
// ge:keywords r_scale render-scale r_scale_sharpen upscale-sharpen r_particles bind_setting
// ge:skill classic shooter render
// ge:test tests/classic_look_test.cpp
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/app/look_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

#include "bsp/map_fog.hpp"
#include "console/words.hpp"
#include "core/libm/libm.hpp"
#include "render/explosion_cvars.hpp"
#include "shooters_edge/classic/classic_mode.hpp"

namespace ge::classic::look {

namespace ba = ge::bsp::app;
namespace gr = ge::render;
namespace gc = ge::console;

using namespace detail::look;

void bind_setting(gc::Cvars& cv, const gc::CvarSpec& spec, bool* field) { bind(cv, spec, field); }
void bind_setting(gc::Cvars& cv, const gc::CvarSpec& spec, std::string* field) {
  bind(cv, spec, field);
}

void add_cvars(ge::console::Console& con, Picture& picture) {
  auto& cv = con.cvars();
  bind(cv, ge::classic::classic_switch_spec(), &picture.classic);
  // The modern look's real-time lights, exposure and bloom make a spark or a blast's light at the
  // classic's strength wash a room out, so its defaults turn them down.
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_fx_lights",
            .flags = gc::kArchive,
            .help = "How much light explosions, rockets and shots throw in the modern look.",
            .min = 0,
            .max = 4,
            .values = "0: none; 0..4: that many times the classic's (0.2 the default)",
            .related = "r_fx_lights_reach r_fx_lights_bold"},
           &picture.fx_lights));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_fx_lights_reach",
            .flags = gc::kArchive,
            .help = "How far the light of a rocket, a shot and an explosion reaches in the modern "
                    "look.",
            .kind = gc::CvarKind::boolean,
            .values = "0: no further than the game's own, so it tells you nothing the game would "
                      "not (as every competition ruleset has it); 1: as far as a light that "
                      "bright would, throwing longer shadows (the default)",
            .related = "r_fx_lights r_shadows_live"},
           &picture.fx_lights_reach),
      "1");
  bind(cv,
       {.name = "r_fx_lights_bold",
        .flags = gc::kArchive,
        .help = "How boldly rockets, shots, explosions, gun flashes and powerups light the room, "
                "where the rooms are lit live: bright enough that players and items throw long "
                "shadows as one goes by.",
        .min = 0,
        .max = 1,
        .values = "0: a faint glow (as every competition ruleset has it); 0.5: half way; 1: bold "
                  "light and shadows (the default)",
        .related = "r_fx_lights r_living r_shadows_live"},
       &picture.fx_lights_bold);
  ge::classic::classic_mode(gr::add_blast_cvars(cv, picture.smoke_speed, gc::kArchive));
  bind(cv,
       {.name = "r_explosions_bend",
        .flags = gc::kArchive,
        .help = "What the fire of an explosion bends to, with r_explosions on.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 2,
        .values = "0: only the surface it went off against; 1: the walls, floors, roofs and doors "
                  "round it (as every competition ruleset has it, so a blast tells nothing of who "
                  "stands by it); 2: the players and monsters beside it too (the default)",
        .related = "r_explosions r_explosions_smoke_speed"},
       &picture.explosions_bend);
  bind(cv,
       {.name = "scr_centertime",
        .flags = gc::kArchive,
        .help = "How long a message in the middle of the screen stays, in seconds.",
        .min = 0,
        .max = 60,
        .values = "0..60: the seconds it stays (2 the default)",
        .related = "scr_printspeed"},
       &picture.centre_time);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_fx_glow",
            .flags = gc::kArchive,
            .help = "How bright sparks and embers glow in the modern look.",
            .min = 0,
            .max = 4,
            .values = "0: unlit; 0..4: that many times the classic's (0.15 the default)"},
           &picture.fx_glow));
  // Every game's (docs/porting-games.md § One name, one meaning): the lightmaps' scale (Quake II's
  // r_modulate and QuakeWorld's, 1 in both) and the textures' slant taps (QuakeWorld's and Quake
  // II's r_anisotropy; Quake II's layer gives its 1).
  bind(cv,
       {.name = "r_modulate",
        .flags = gc::kArchive,
        .help = "How strongly the maps' light shows: their light times this.",
        .min = 0,
        .max = 1000000,
        .values = "1: as the maps were lit; 2: twice as bright",
        .related = "r_lightmap gamma"},
       &picture.light_modulate);
  bind(cv,
       {.name = "r_anisotropy",
        .flags = gc::kArchive,
        .help = "How sharp the textures stay on surfaces seen at a slant, when they are smoothed.",
        .min = 0,
        .max = 16,
        .values = "0: the renderer's own; 1: off; 2..16: that many samples, sharper",
        .related = "r_texturemode r_picmip"},
       &picture.anisotropy);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_bloom_strength",
            .flags = gc::kArchive,
            .help = "The modern look's bloom, read when the picture is built.",
            .min = 0,
            .max = 1,
            .values = "0: none; 0..1: that strength (0.08 the default)"},
           &picture.bloom));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_lava_glow",
            .flags = gc::kArchive,
            .help = "How much the lava lights the walls round it in the modern look.",
            .min = 0,
            .max = 4,
            .values = "0: none; 0..4: that strength (0.02 the default)"},
           &picture.lava_glow));
  ge::classic::classic_mode(bind(cv,
                                 {.name = "r_lava_bright",
                                  .flags = gc::kArchive,
                                  .help = "How brightly the lava itself glows in the modern look.",
                                  .min = 0,
                                  .max = 8,
                                  .values = "0: dark; 0..8: that many times the default (1)",
                                  .related = "r_lava_glow"},
                                 &picture.lava_bright));
  bind(cv,
       {.name = "r_lerpmodels",
        .flags = gc::kArchive,
        .help = "Whether the models' animation is drawn between their frames, so a figure moves "
                "smoothly.",
        .kind = gc::CvarKind::boolean,
        .values = "0: each frame as the game steps it; 1: smoothly (the default)",
        .related = "r_lerpmove"},
       &picture.lerp_models);
  bind(
      cv,
      {.name = "r_lerpmove",
       .flags = gc::kArchive,
       .help = "Whether what moves (players, monsters, missiles, doors and lifts, your own eye) is "
               "drawn between the frames it is sent in, in your own game, on a server joined, in a "
               "demo and on TV alike.",
       .kind = gc::CvarKind::integer,
       .min = 0,
       .max = 2,
       .values = "0: where each frame puts them; 1: straight between frames, a monster's strides "
                 "over their time; 2: between frames with each move's speed carried on across "
                 "them, a demo's uneven players and rockets evened out too (the default)",
       .related = "r_lerpmodels demo_speed"},
      &picture.lerp_move);
  // One setting in every mode: a joined server's spelling and a demo's are this one.
  cv.add_synonym("cl_lerp", "r_lerpmove");
  cv.add_synonym("demo_lerp", "r_lerpmove");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_arrival",
            .flags = gc::kArchive,
            .help = "How strongly your own arrival, at a spawn or a teleporter's far end, tints "
                    "and streaks the edges of the view for a moment, with r_warps on in the "
                    "modern look.",
            .min = 0,
            .max = 1,
            .values = "0: none; 0..1: that strength (1 the default)"},
           &picture.arrival),
      "0");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_bubbles_share",
            .flags = gc::kArchive,
            .help = "The share of the bubbles rising under water that is drawn, in either look.",
            .min = 0,
            .max = 1,
            .values = "0: none; 0..1: that share, 1 every one the game blows (0.3 the default)"},
           &picture.bubbles_share));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_blood_time",
            .flags = gc::kArchive,
            .help = "How long blood stays on the walls and the floors with r_blood on, darkening "
                    "as it dries.",
            .min = 0,
            .max = 3600,
            .values = "0: until newer marks need its place; 1..3600: that many seconds, drying in "
                      "the first half and fading at the end (120 the default)"},
           &picture.blood_time));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_blood_reflect",
            .flags = gc::kArchive,
            .help = "How strongly wet pools of blood mirror the room, with r_blood and "
                    "r_reflections on.",
            .min = 0,
            .max = 2,
            .values = "0: no reflections; 0..2: that share of what the wet blood's gloss and the "
                      "angle give, a dried pool mirroring nothing at any strength (1 the default)"},
           &picture.blood_reflect));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_ao_radius",
            .flags = gc::kArchive,
            .help = "How far a figure still darkens the floor beside it, with r_ao on; a wall or a "
                    "step the surface beside it too while r_living is off.",
            .min = 8,
            .max = 256,
            .values = "8..256: that many units (48 the default, about a crate's width)"},
           &picture.ao_radius));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_ao_strength",
       .flags = gc::kArchive,
       .help =
           "How dark the floor grows close under a figure, with r_ao on; the closed corners too "
           "while r_living is off.",
       .min = 0,
       .max = 1,
       .values = "0: no darkening; 0..1: that share of the light the closest floor loses (0.8 the "
                 "default)"},
      &picture.ao_strength));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_blood_amount",
            .flags = gc::kArchive,
            .help = "How much bodies bleed with r_blood on: the spray, the splashes and pools, the "
                    "stains on the body and its drips.",
            .min = 0,
            .max = 3,
            .values = "0: no blood; 0..3: that much of it, more drops, bigger splashes, pools and "
                      "stains (1 the default)"},
           &picture.blood_amount));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_blood_gibs",
       .flags = gc::kArchive,
       .help = "How much blood a body throws when it bursts into pieces, with r_blood on: "
               "the blood flies out from the burst with its push, splashes the walls, the "
               "ceiling and the floor, runs down the walls, drips from the ceiling and pools.",
       .min = 0,
       .max = 2,
       .values = "0: none beyond the pieces' own trails; 1: a body's worth, about two and a half "
                 "litres (the default); 2: four times that, far more than any body holds"},
      &picture.blood_gibs));
  bind(cv,
       {.name = "r_particles_scale",
        .flags = gc::kArchive,
        .help = "How large the specks the effects throw are: blood, sparks, where a shot or a "
                "nail hits, trails.",
        .min = 0.25,
        .max = 8,
        .values = "1: their own size (the default); 0.25..8: that many times it (2 or 3 shows "
                  "plainly where a shot lands)"},
       &picture.particle_scale);
  bind(cv,
       {.name = "r_scale",
        .flags = gc::kArchive,
        .help = "The size the 3D picture is drawn at against the window's; under 1 it is drawn "
                "smaller, smoothed over time and upscaled, faster and a little softer.",
        .min = 0.25,
        .max = 1,
        .values = "1: the window's size (the default); 0.5: half of it a side, a quarter of the "
                  "pixels; 0.25: a quarter a side (any other value draws at the nearest of these)"},
       &picture.render_scale);
  bind(cv,
       {.name = "r_scale_sharpen",
        .flags = gc::kArchive,
        .help =
            "How much the picture is sharpened after it is smoothed (r_scale_smooth 1 to 4), most "
            "where it is flat and least at edges already sharp.",
        .min = 0,
        .max = 1,
        .values = "0.5: about the detail r_scale 1 shows (the default); 0: none; 1: the most"},
       &picture.scale_sharpen);
  bind(
      cv,
      {.name = "r_scale_smooth",
       .flags = gc::kArchive,
       .help =
           "How the picture is smoothed, and how one smaller than the window (r_scale under 1) is "
           "enlarged to it: each of its pixels a crisp square, smoothed over time, sharpened along "
           "its edges, or rebuilt over time with locks on fine detail, or rebuilt by Apple's "
           "MetalFX on a Mac. At r_scale 1 it smooths the modern look's jagged edges.",
       .kind = gc::CvarKind::integer,
       .min = 0,
       .max = 4,
       .values = "0: crisp squares; 1: smoothed over time and sharpened (the default); 2: each "
                 "frame enlarged along its edges and sharpened (FSR 1, nothing at r_scale 1); 3: "
                 "rebuilt over time "
                 "with fine detail held and sharpened (FSR 2); 4: rebuilt over time by MetalFX "
                 "on Apple's GPUs, and as 3 elsewhere (a choice of look: on an M3 Max at 1440p it "
                 "drew fewer frames than r_scale 1)"},
      &picture.scale_smooth);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_water_specks",
            .flags = gc::kArchive,
            .help = "How many specks float in the water round you while you swim under it in the "
                    "modern look.",
            .min = 0,
            .max = 1,
            .values = "0: none (the default); 0..1: that share of the water's own"},
           &picture.water_specks));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_slime_glow",
            .flags = gc::kArchive,
            .help = "How much the slime's green glow lights the walls round it in the modern look.",
            .min = 0,
            .max = 4,
            .values = "0: none; 0..4: that strength (1 the default)"},
           &picture.slime_glow));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_slime_fumes",
            .flags = gc::kArchive,
            .help = "How high the fumes stand over the slime in the modern look.",
            .min = 0,
            .max = 4,
            .values = "0: none; 0..4: that many times the default (1)",
            .related = "r_slime_glow"},
           &picture.slime_fumes));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_glow_strength",
       .flags = gc::kArchive,
       .help = "How bright the glowing parts of the walls, windows and lamps' panels, are in "
               "the modern look.",
       .min = 0,
       .max = 2,
       .values = "0: unlit; 0..2: that many times as the classic draws them (0.6 the default)"},
      &picture.glow));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_flashlight",
            .flags = gc::kArchive,
            .help = "A flashlight worn on the right of your chest, in the modern look. It lights "
                    "what you face and throws real shadows.",
            .min = 0,
            .max = 2,
            .values = "0: none (the default); 1: comes on by itself where it is dark; 2: always on",
            .related = "r_flashlight_brightness, r_flashlight_width, r_flashlight_kelvin, "
                       "r_flashlight_inertia, r_flashlight_movement"},
           &picture.flashlight),
      "0");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_flashlight_brightness",
            .flags = gc::kArchive,
            .help = "How bright the flashlight is.",
            .min = 0,
            .max = 4,
            .values = "0: unlit; 1: the default; up to 4: that many times as bright",
            .related = "r_flashlight"},
           &picture.flashlight_brightness));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_flashlight_width",
       .flags = gc::kArchive,
       .help = "How wide the flashlight's beam is. The same light in a narrow beam is brighter and "
               "reaches further; in a wide one it lights what is near.",
       .min = 0.3,
       .max = 2,
       .values = "0.3: a narrow beam, far; 1: the default; 2: wide, near",
       .related = "r_flashlight"},
      &picture.flashlight_width));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_flashlight_kelvin",
       .flags = gc::kArchive,
       .help = "The flashlight's colour as a temperature, in kelvin: low is warm, high is cold.",
       .min = 1500,
       .max = 12000,
       .values = "2700: an old bulb; 5000: the default; 6500: white; 8000: bluish",
       .related = "r_flashlight"},
      &picture.flashlight_kelvin));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_flashlight_inertia",
       .flags = gc::kArchive,
       .help = "How softly the flashlight follows when you turn: higher is smoother and further "
               "behind.",
       .min = 0,
       .max = 4,
       .values = "0: fixed to your view; 1: the default; up to 4: slow and heavy",
       .related = "r_flashlight"},
      &picture.flashlight_inertia));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_flashlight_movement",
       .flags = gc::kArchive,
       .help = "How much the flashlight sways with your steps, dips when you land and moves with "
               "your breath.",
       .min = 0,
       .max = 4,
       .values = "0: it only turns; 1: the default; up to 4: that many times as much",
       .related = "r_flashlight"},
      &picture.flashlight_movement));
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_fire_glow",
       .flags = gc::kArchive,
       .help = "How bright the torches', braziers' and bonfires' flames burn in the modern look.",
       .min = 0,
       .max = 4,
       .values = "0: unlit; 0..4: that many times as made (1 the default)"},
      &picture.fire_glow));
  bind(cv,
       {.name = "r_fill_shadows",
        .flags = gc::kArchive,
        .help = "Whether every map light throws a figure's shadow, the unseen fill lights too. "
                "With r_light_sources on, the unseen lights throw none either way.",
        .min = 0,
        .max = 1,
        .values =
            "0: only lights whose source shows, flames, globes and lamps at their glowing fittings "
            "(the default); 1: every light, and a figure darkens the light bounced round him",
        .related = "r_light_sources"},
       &picture.fill_shadows);
  bind(cv,
       {.name = "r_light_sources",
        .flags = gc::kArchive,
        .help = "Where the map's light comes from in the modern look: only the lamps, the sky and "
                "the glowing pools the player can see throw shadows.",
        .min = 0,
        .max = 2,
        .values = "0: every light where the map placed it, as before; 1: the lights hanging unseen "
                  "in the air give their light but throw no shadows; 2: those lights are moved to "
                  "the nearest lamp, sky opening or pool they can see, so the light and the "
                  "shadows come from it (the modern look's)",
        .related = "r_light_accents"},
       &picture.light_sources);
  bind(cv,
       {.name = "r_light_accents",
        .flags = gc::kArchive,
        .help = "Whether the bright details, a red button, a rune or an exit sign, light the walls "
                "round them in their own colour in the modern look.",
        .min = 0,
        .max = 1,
        .values = "0: no; 1: a small glow of their colour, throwing no shadow (the modern look's)",
        .related = "r_light_sources"},
       &picture.light_accents);
  bind(
      cv,
      {.name = "r_lamps",
       .flags = gc::kArchive,
       .help = "Where lamps and torches hang in a map that lights its rooms from empty spots in "
               "the air, in the modern look. They are only seen: nothing bumps into one.",
       .min = 0,
       .max = 2,
       .values =
           "0: none, the map's own lamps alone shine, and a room without one keeps a soft light "
           "that throws no shadows; 1: at every light, on the nearest ceiling or wall; 2: only "
           "where someone would hang one, as high as the map's own, and a light with no such place "
           "goes out (the modern look's)",
       .related = "r_light_sources r_living"},
      &picture.lamps);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_figure_shadows",
            .flags = gc::kArchive,
            .help = "Whether a figure darkens another standing in its light, in the modern look.",
            .min = 0,
            .max = 1,
            .values =
                "0: none, the figures' shadows fall on the floors and walls alone; 1: from the "
                "moving lights and the map's lamps, bent through a water surface between "
                "(the default)",
            .related = "r_fill_shadows"},
           &picture.figure_shadows),
      "0");
  bind(cv,
       {.name = "r_shadows_lights",
        .flags = gc::kArchive,
        .help = "How many lights throw the figures' shadows at once, the ones that light them "
                "most, with r_shadows_live at medium or high. Where the lamps' own light is on "
                "(r_living), each figure throws a quarter of that many.",
        .min = 1,
        .max = ba::kCasterLights,
        .values = "1..16: that many lights, the farthest left out first (12 the default)",
        .related = "r_shadows_live r_shadows_moving r_shadows_live_quality r_living"},
       &picture.shadows_lights);
  bind(cv,
       {.name = "r_shadows_moving",
        .flags = gc::kArchive,
        .help = "How many moving lights, a muzzle flash, a blast or a fireball going by, throw "
                "the map's own shadows too, with r_shadows_live at medium or high.",
        .min = 0,
        .max = kMostMovingShadows,
        .values = "0: none, each lights through the walls as the classic's did; 1..4: the nearest "
                  "that many (2 the default)",
        .related = "r_shadows_lights r_shadows_live_quality"},
       &picture.shadows_moving);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_raytrace",
            .flags = gc::kArchive,
            .help =
                "Whether the modern look finds its shadows by tracing rays through the map and "
                "the figures: every light casts, the moving ones too, and the corners' shade "
                "(r_ao) is traced as well; at 2 the shiny floors also mirror what is off screen; "
                "at 3 "
                "a fireball's or a blast's light also bounces off the walls it strikes, into the "
                "rooms round them. Costly on a slow graphics card.",
            .min = 0,
            .max = 3,
            .values = "0: off, the shadow maps (the default); 1: traced shadows and shade; "
                      "2: reflections traced too; 3: the moving lights' bounce too",
            .related = "r_raytrace_rays r_shadows_live r_ao"},
           &picture.raytrace),
      "0");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_raytrace_rays",
            .flags = gc::kArchive,
            .help = "How many rays each spot on screen sends toward each light with r_raytrace on: "
                    "more make the soft edges of the shadows smoother and cost more.",
            .min = 1,
            .max = 8,
            .values = "1..8: that many rays (2 the default)",
            .related = "r_raytrace"},
           &picture.raytrace_rays));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_raytrace_half",
            .flags = gc::kArchive,
            .help = "Whether the traced shadows of the moving lights (a blast, a shot, a fireball) "
                    "are worked out at half the screen's size and smoothed over the frames; off, "
                    "every pixel traces its own, which measured a little faster and as sharp.",
            .min = 0,
            .max = 1,
            .values = "0: every pixel (the default); 1: half size, smoothed",
            .related = "r_raytrace r_raytrace_rays"},
           &picture.raytrace_half));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_living",
            .flags = gc::kArchive,
            .help = "Whether the modern look lights the rooms by the map's lamps as they burn, "
                    "in place of the light painted on its walls: shadows as sharp as they are "
                    "near, light that turns round every bump, and rockets, blasts and players "
                    "that light and shade the room for real. The map's light is worked out when "
                    "it loads, and the painted light shows until it is ready.",
            .min = -1,
            .max = 1,
            .values = "-1: what suits the game: on in every one (the default); 0: the light "
                      "painted on the walls; 1: the lamps' own light",
            .related = "r_living_mood r_raytrace r_rebake"},
           &picture.living),
      "0");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_living_mood",
            .flags = gc::kArchive,
            .help = "How closely the light of r_living keeps each room as bright or as dark as "
                    "the map's maker painted it. A change is worked out over the next seconds.",
            .min = -1,
            .max = 1,
            .values = "-1: what suits the game's maps (the default): 0 in Quake, 1 in Quake II and "
                      "Quake III Arena; 0: the lamps alone decide; 1: as bright as painted",
            .related = "r_living"},
           &picture.living_mood));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_living_bright",
            .flags = gc::kArchive,
            .help = "How bright the light of r_living is shown, everywhere alike.",
            .min = -1,
            .max = 8,
            .values = "-1: what suits the game's maps (the default): 1.2 in Quake, 3 in "
                      "Quake II, 2.6 in Quake III Arena; 1: half as bright as 2",
            .related = "r_living r_living_mood r_living_dark"},
           &picture.living_bright));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_living_dark",
            .flags = gc::kArchive,
            .help = "How far your eye opens in the dark corners of a room lit by r_living. What "
                    "a lamp lights well stays as it is.",
            .min = -1,
            .max = 8,
            .values = "-1: what suits the game's maps (the default): 0 in Quake, 2 in Quake II, "
                      "0.7 in Quake III Arena; 0: as dark as the lamps leave them; 2: the darkest "
                      "three times as bright",
            .related = "r_living r_living_bright"},
           &picture.living_dark));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_living_shadows",
            .flags = gc::kArchive,
            .help = "How clear the shadows are that players, monsters and items throw from lamps "
                    "and torches in the light of r_living. The rooms stay as bright.",
            .min = -1,
            .max = 1,
            .values = "-1: what suits the game's maps (the default): 1 in Quake II and Quake III "
                      "Arena, 0 in the others; 0: as the map's soft light leaves them; 1: clearest",
            .related = "r_living r_living_mood r_shadows_live r_shadows_lights"},
           &picture.living_shadows));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_reflections_strength",
            .flags = gc::kArchive,
            .help = "How strongly shiny floors mirror the room, with r_reflections on.",
            .min = 0,
            .max = 2,
            .values = "0: no reflections; 0..2: that share of what the floor's gloss and the angle "
                      "give, rough stone and metal mirroring nothing at any strength (0.1 the "
                      "default, a hint of the room)"},
           &picture.reflect));
  bind(cv,
       {.name = "r_mirrors",
        .flags = gc::kArchive,
        .help = "What shiny floors, wet blood, water, windows and teleporters mirror.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 2,
        .values = "0: nothing, water and windows looking as the game first drew them; 1: all that "
                  "stands before them, each by its own setting (the default); 2: the level alone, "
                  "with no player, item, shot or light of theirs drawn into the reflection, so "
                  "it tells you nothing you do not already see (as every competition ruleset has "
                  "it). Mirrors a "
                  "map was made with always work",
        .related = "r_reflections r_glass r_blood_reflect r_water_clear"},
       &picture.mirrors);
  bind(cv,
       {.name = "r_reflections_probe",
        .flags = gc::kArchive,
        .help = "Whether reflections keep what lies outside the screen, with r_reflections on.",
        .min = 0,
        .max = 1,
        .values = "0: shiny floors, wet blood and water mirror only what is on the screen, the "
                  "reflection fading as the view turns away (the default); 1: the room round "
                  "the eye is drawn six more times a frame, small, and fills in the rest, the "
                  "steel of a held weapon too"},
       &picture.reflect_probe);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_glass",
            .flags = gc::kArchive,
            .help = "How finely the windows of the modern look, real panes of glass, mirror the "
                    "room, the sky and you. They glow with the light behind them and leave with "
                    "the pane when it is shot out.",
            .min = 1,
            .max = 3,
            .values = "1: three rooms mirrored at a time, small, without the people in them; 2: "
                      "six rooms, finer, looked at again "
                      "as doors open and lamps change, and whoever stands before the pane; 3: "
                      "eight rooms, finest (the default)",
            .related = "r_reflections"},
           &picture.glass),
      "1");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_fire_speed",
            .flags = gc::kArchive,
            .help = "How fast the torches', braziers' and bonfires' flames puff, churn and flicker "
                    "in the modern look.",
            .min = 0,
            .max = 2,
            .values = "0: frozen; 0..2: that many times a real fire's of their size, a torch "
                      "puffing about three times a second (1 the default)"},
           &picture.fire_pace),
      "1");  // said, not left to the default: a game's own r_fire_speed has another
  ge::classic::classic_mode(bind(
      cv,
      {.name = "r_water_speed",
       .flags = gc::kArchive,
       .help = "How fast the pools' water moves, its swell, chop and ripples, in the modern look.",
       .min = 0,
       .max = 2,
       .values = "0: still; 0..2: that many times a real water's (0.7 the default)"},
      &picture.water_pace));
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_skies_airliners",
            .flags = gc::kArchive,
            .help = "Airliners crossing the modern sky high over the map, with their vapour trails "
                    "by day and their lights at night.",
            .min = 0,
            .max = 12,
            .values = "0: none (the default); 1..12: that many in the air at once",
            .related = "r_skies"},
           &picture.airliners),
      "0");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_farland",
            .flags = gc::kArchive,
            .help = "The land round the map seen over its walls from high up.",
            .kind = gc::CvarKind::text,
            .values =
                "auto: only what the map's sky holds (the default); off: the same; alps: alpine "
                "peaks; fjord: a fjord; highlands: highlands; winter: a winter land; "
                "dolomites: dolomites; sierra: a sierra; volcano: volcanoes; arctic: arctic "
                "ice; xeno: an alien land; ember: an ember land; rime: a rime land"},
           &picture.far_land),
      "off");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_player_model",
            .flags = gc::kArchive,
            .help = "The figure every player is drawn as in Quake and QuakeWorld.",
            .kind = gc::CvarKind::text,
            .values = "classic: the game's own (the default), in the skins players choose; warden: "
                      "a battle-worn warrior in plate, in each player's shirt and pants colours"},
           &picture.player_model),
      "classic");
  bind(cv,
       {.name = "r_skyname",
        .flags = gc::kArchive,
        .help = "A sky box drawn through every map's sky in place of the map's own.",
        .kind = gc::CvarKind::text,
        .values = "\"\": each map's own sky (the default); TEXT: the sky box of that name, "
                  "its six pictures under env/ or gfx/env/",
        .related = "sky r_skyfog"},
       &picture.sky_name);
  bind(cv,
       {.name = "r_texturemode",
        .flags = gc::kArchive,
        .help = "How the walls' textures are smoothed.",
        .kind = gc::CvarKind::text,
        .values = "\"\": as the look draws them (the default); TEXT: GL_NEAREST and the other "
                  "nearest modes for crisp square texels, GL_LINEAR_MIPMAP_LINEAR and the other "
                  "linear modes for smooth ones",
        .related = "r_anisotropy r_picmip"},
       &picture.texture_mode);
  detail::look::add_world_cvars(con, picture);
}

}  // namespace ge::classic::look
