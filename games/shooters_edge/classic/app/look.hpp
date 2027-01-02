// A SHOOTER'S TWO LOOKS (docs/shooters-edge.md § The picture): one switch over the world's renderer
// (bsp/app/bsp_draw.hpp) and the post pass (render/post.hpp), and every picture setting a shooter
// on classic maps shares, whatever the game.
//
// - CLASSIC: the maps as they were made to look: each texel a crisp square, the lightmaps' light
//   and its styles, the liquids warped, the map's own sky; no bloom; and the picture's colours
//   pulled to the nearest of the game's 256 by the post pass's grade (`palette_grade`).
// - MODERN: the same faces under the engine's world: filtered textures, the map's own light
//   multiplied as its game multiplied it (lightmaps, painted_light: as dark and as bright as the
//   classic look) with the figures' shadows on it, our sky, water, lava and slime, and bloom.
//
// THE STOPS (`Stops`): the three dearest enhancements, the shadows, the water and the skies, each
// drawn at one of four: OFF (its classic-enhance switch off: the classic original) or on at LOW,
// MEDIUM or HIGH (its `<switch>_quality`, high the default and the whole of it). A stop sets the
// passes' parameters or leaves a pass out, never a code path of its own (`world_options`,
// client/world/world_extras.hpp, the sky's `cloud_at` and `far_land_at` in
// client/world/world_draw.cpp). A game's quality preset writes them with the rest of the picture
// (Shooter's Edge's menu/quality.hpp).
//
// The player tunes the picture with the cvars `add_cvars` registers over a `Picture`: vid_classic
// (classic mode, enhance_switches.hpp) picks the look, and r_fx_lights, r_fx_glow and
// r_bloom_strength set how much light the effects throw, how bright a spark glows and how much
// bloom the modern look mixes in, r_lava_glow and r_slime_glow how much the pools light the walls
// round them (the classic keeps its own: full lights, full glow, no bloom, and the pools' light
// baked in the lightmaps); `gamma` brightens either look through the post pass's grade
// (`gamma_grade`).
//
// A GAME'S DEFAULTS: `add_cvars` takes the values the Picture holds at the call as the cvars'
// defaults, so a game sets its own (a classic look, other strengths) before registering; the
// member initializers below are the shared defaults, the modern look's tuning.
//
// ge:summary A shooter's classic and modern looks: the picture's cvars with a game's defaults, the
// world's options, the post's, the palette grade
// ge:keywords painted_light classic-light
// ge:keywords look classic modern vid_classic r_fx_lights r_fx_glow r_bloom_strength r_lava_glow
// ge:keywords ce-switches
// ge:keywords stops quality-stop r_shadows_live_quality r_water_quality r_skies_quality
// ge:keywords custom_stops
// r_slime_glow cvars palette grade quantize gamma brightness gamma_grade
// crisp bloom shooter picture picture-settings game-defaults r_waterwarp water-wobble
// r_particles_scale
// ge:skill classic shooter render
// ge:test tests/classic_look_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/app/bsp_air.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/map.hpp"
#include "console/console.hpp"
#include "render/post.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/app/q3_fx_switches.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/classic/sign_switches.hpp"
#include "shooters_edge/classic/sky_typed.hpp"

namespace ge::classic::look {

enum class Look : uint8_t { classic, modern };

// A row's stop, cheapest first: the switch off, then on at its three levels.
enum class Stop : uint8_t { off, low, medium, high };
struct Stops {
  Stop shadows = Stop::high, water = Stop::high, skies = Stop::high;
};
// "low", "medium" or "high"; false for any other word.
bool parse_level(std::string_view word, Stop* out);
const char* stop_name(Stop stop);
// "classic" or "modern"; false for any other word.
bool parse_look(std::string_view word, Look* out);
const char* look_name(Look look);

// The most moving lights that throw the map's own shadows at once (r_shadows_moving): each is a
// cube of the walls drawn afresh every frame.
inline constexpr int kMostMovingShadows = 4;

// The picture as the player set it (the r_ cvars); the defaults are the modern look's tuning.
struct Picture {  // NOLINT(clang-analyzer-optin.performance.Padding): one a window, read by name
  bool classic = false;    // vid_classic: the classic drawing, else the modern
  double fx_lights = 0.2;  // r_fx_lights: the dynamic lights' strength, the classic's 1
  bool fx_lights_reach =
      true;                   // r_fx_lights_reach: off, a shot's reaches no further than the game's
  double fx_lights_bold = 1;  // r_fx_lights_bold: how far up to lights that throw bold shadows
  int explosions_bend = 2;  // r_explosions_bend: what a blast bends to (0 none, 1 level, 2 bodies)
  double smoke_speed = 1;   // r_explosions_smoke_speed: how fast a blast's smoke clears, 1 as made
  double fx_glow = 0.15;    // r_fx_glow: the glowing particles' light, the classic's 1
  double bloom = 0.08;      // r_bloom_strength: the bloom's share, 0 none
  double lava_glow = 0.02;  // r_lava_glow: the lava's light on the walls round it, 0 none
  double glow =
      0.6;  // r_glow_strength: the glowing texels' light (windows, lamps), 1 the classic's
  double slime_glow = 1;   // r_slime_glow: the slime's faint green light, 0 none
  double lava_bright = 1;  // r_lava_bright: the lava's own glow, times the default
  double slime_fumes = 1;  // r_slime_fumes: the height of the fumes over the slime, 0 none
  double fire_glow = 1;    // r_fire_glow: the flames' own brightness, 1 as made
  double fire_pace = ge::bsp::app::kFirePace;   // r_fire_speed: the flames' pace, 1 a real fire's
  double water_pace = ge::bsp::app::kPoolPace;  // r_water_speed: the pools' pace, 1 real water's
  double gamma = 1;                             // gamma: the picture's brightness, below 1 brighter
  // The maps' light (Quake II's `intensity` and `gl_brightness`, Quake leaving them at these, and
  // every game's `r_modulate`): a face shows its painted colour times its luxel / 255 plus
  // `light_lift`, times `light_modulate` times `light_intensity` (`light_scale`). 2, 1 and 0: a
  // luxel of 128 shows the colour as painted, 255 twice as bright.
  double light_intensity = 2, light_modulate = 1, light_lift = 0;
  // r_anisotropy: the filtered textures' taps (0: the renderer's own 4; 1 none; up to 16).
  double anisotropy = 0;
  // r_fill_shadows: 1 lets every map light throw a figure's shadow and dims the bounce round him,
  // 0 (the default) only the lights whose source shows (bsp/app/bsp_draw.hpp's fill_shadows)
  double fill_shadows = 0;
  // r_light_sources: the map lit from the sources the player sees (bsp/light_sources.hpp): 0 as
  // the map placed its lights; 1 only the lights at a lamp, the sky or a glowing pool throw the
  // figures' shadows, the fill lights none; 2 (the modern look's) the fill lights handed to the
  // nearest source they see too, their light and shadows coming from it, and the rebake's light
  // the one made so (lightmaps/<map>.src.gerb). Read with the map.
  double light_sources = 2;
  // r_light_accents: 1 the bright details (a red button, a rune, an exit sign) light the walls
  // round them in their own colour, with no shadow; 0 none. Read with the map.
  double light_accents = 1;
  // r_lamps, under the living light (client/world/hung_lamps.hpp): 1 hangs a lamp of our own at
  // every light of the map with nothing seen to give it; 2 (the default) only where one would hang,
  // and puts out the rest; 0 none: such lights glow softly and cast no shadow. Read with the map.
  double lamps = 2;
  // r_figure_shadows: 1 (the default) lets a figure darken another in the modern look, from the
  // moving lights and the map's lamps, bent across a pool's surface (effects.hpp's LightWay); 0
  // none (the figures' shadows on the floors and walls stay)
  double figure_shadows = 1;
  // r_shadows_lights: how many lights throw the figures' shadows at once, the ones that light them
  // most (at the medium and high shadow levels; 1 to 16, 12 by default)
  double shadows_lights = 12;
  // r_shadows_moving: how many moving lights (a flash, a blast, a fireball going by) also throw
  // the map's own shadows, the nearest first (at the medium and high shadow levels; 0 to 4, 2 by
  // default)
  double shadows_moving = 2;
  // r_raytrace: the modern look's shadows and contact shade found by rays through the map and the
  // figures (bsp/app/bsp_draw.hpp's Options::raytrace): 0 off (the default), 1 every light's
  // shadows and r_ao by rays. r_raytrace_rays: the rays a pixel a light (1 to 8, 2 by default).
  double raytrace = 0;
  double raytrace_rays = 2;
  // r_raytrace_half: the moving lights' traced shadows at half the screen's size, smoothed over
  // the frames (1), or traced at every pixel (0, the default: measured cheaper).
  double raytrace_half = 0;
  // r_living: the modern look's rooms lit by the map's own lamps as they burn, in place of its
  // painted light (bsp/app/bsp_living.hpp); r_living_mood: how much of the painted light's
  // brightness it keeps, 0..1, read as the map's light is worked out; r_living_bright: how bright
  // it is shown; r_living_dark: how far the eye opens in the dark; r_living_shadows: how much
  // of the soft light the lamps take over, so their shadows show. -1: what suits the game's maps
  // (client/world/world_living.hpp's living_wanted and living_look).
  double living = -1;
  double living_mood = -1;
  double living_bright = -1;
  double living_dark = -1;
  double living_shadows = -1;
  // r_flashlight, the lamp on the player's chest (client/view/flashlight.hpp): 0 none, 1 on by
  // itself in the dark, 2 always on; how bright it is, how wide its beam (narrow reaches further),
  // its colour as a temperature (K), how softly it follows a turn, how much it moves with his
  // steps.
  int flashlight = 0;
  double flashlight_brightness = 1, flashlight_width = 1, flashlight_kelvin = 5000;
  double flashlight_inertia = 1, flashlight_movement = 1;
  // r_reflections_strength: how strongly shiny floors mirror the room under r_reflections, 1 the
  // whole of what the gloss and the angle give; 0.1 by default, a hint of the room (Niclas's pick,
  // 2026-11-19)
  double reflect = 0.1;
  // r_reflections_probe: 1 draws the room round the eye into a small cube each frame
  // (render/room_probe.hpp) for the reflections to fall back to where the screen's picture ends
  // (a floor looked down on mirrors the wall behind the eye's view); 0 (the default) none.
  double reflect_probe = 0;
  // r_glass: the maps' windows as real panes that mirror and are lit by the rooms on both their
  // sides (bsp/windows.hpp, bsp/app/bsp_glass.hpp); 1 to 3 how many rooms the panes
  // keep and how finely (glass_settings).
  double glass = 3;
  // r_ao_radius: how far, in map units, a wall or a figure still shades a surface beside it under
  // r_ao; r_ao_strength: how much of the light the closed corners lose (0..1).
  double ao_radius = 48;
  double ao_strength = 0.8;
  // r_blood_time: how long blood stays on the walls and floors under r_blood, s; its drying and
  // its fading shortened to fit a short one; 0 until its place is needed for a newer mark.
  double blood_time = 120;
  // r_blood_reflect: how strongly a wet pool of blood mirrors the room under r_blood and
  // r_reflections, 1 the whole of what its gloss and the angle give; 0 none.
  double blood_reflect = 1;
  // r_blood_amount: how much a body bleeds under r_blood, 1 as drawn: the drops thrown, the
  // splashes and pools, the wounds' stains and runs and their drips; 0 none.
  double blood_amount = 1;
  // r_blood_gibs: how much blood a body bursting into pieces throws under r_blood, 1 a body's own
  // (about 2.5 litres), 2 four times it; 0 none beyond the classic pieces' trails.
  double blood_gibs = 1;
  // The classic-enhance switches: each enhancement the modern look draws over the pack, on or off;
  // with r_enhance 0 every one reads off (`apply_enhance`), the switches' cvars keeping the
  // player's.
  ge::classic::Switches ce;
  // What a player with little memory (a browser's page) has room for; no setting changes them.
  uint64_t wall_texels = 0;      // the most a map's walls take, upscaled (0: what a GPU takes)
  uint32_t picture_side = 4096;  // the widest a full-colour game's picture is kept
  // r_enhance: classic enhance as a whole, 0 the pack as it is whatever each classic-enhance switch
  // says. Classic enhance registers it with the switches (enhance/app/look_cvars.hpp); a
  // build without it sets it 0, so every switch reads off.
  bool enhance = true;
  bool enhance_applied = true;  // r_enhance as `apply_enhance` last applied it
  // r_virtual_textures: the map's textures streamed a page at a time (bsp/app/atlas_pages.hpp)
  // instead of held whole on the GPU; from the next map. Classic enhance registers it.
  bool virtual_textures = false;
  // r_shadows_live_quality, r_water_quality, r_skies_quality: low, medium or high, each its
  // switch's level when on (Stops).
  std::string shadows_quality = "high", water_quality = "high", skies_quality = "high";
  ge::bsp::app::AirCvars air;  // sv_wind and its kin, sv_hour: the wind and the sun's hour
  // r_farland: the land round the map seen over its walls from high up (render/far_land.hpp):
  // auto or off (what the map's sky holds and no more) or a kind's name; read when the world is
  // made.
  std::string far_land = "auto";
  // r_skies_airliners: how many airliners fly over at once with their trails (render/aircraft.hpp);
  // none by default, as no classic world has them.
  int airliners = 0;
  // r_player_model: the figure Quake's players are drawn as: classic (the game's own) or one of
  // ours by name (shooters_edge/classic/own_figure.hpp); read when the world is made.
  std::string player_model = "classic";
  // Our own weapons, ammunition, armour and health drawn in the game's places, on the floor and in
  // every player's hands (shooters_edge/classic/own_weapons.hpp, own_items.hpp, view/weapons.hpp):
  // classic remix's `cr_items se`, no setting of the picture's; read when the world is made.
  bool own_things = false;
  // r_skyname: the sky box drawn through every map's sky in place of the one its settings name
  // (client/content/files.hpp's `sky_box_files`); empty, each map's own. Read when the world is
  // made.
  std::string sky_name;
  // `sky <name> [rotate] [axis x y z]`: the sky box typed for one map
  // (shooters_edge/classic/sky_typed.hpp).
  SkyTyped sky_typed;
  // r_texturemode: how the map's textures are sampled, either look: empty the look's own (the
  // classic crisp, the modern filtered); a mode whose first filter is nearest (GL_NEAREST,
  // GL_NEAREST_MIPMAP_NEAREST, ...) crisp, each texel a square; one that starts linear filtered
  // (`crisp_textures`).
  std::string texture_mode;
  // r_loadlit: 1 a map's coloured light read from its .lit file (client/content/files.hpp's
  // `map_lit`) and fetched from a server joined when the files lack it; 0 every map in its own grey
  // light.
  bool load_lit = true;
  // r_colored_lights: whether the light keeps its colour, in every game and either look: the map's
  // light (its lightmaps, a .lit's, its rebake and its lamps, the light it gives the figures) and
  // the moment's lights (flashes, rockets, blasts). 0 every light a grey of its brightest channel
  // (as bright as the software renderers showed a coloured light), 1 each in
  // its colour, 2 as the game's own renderer first drew it (`lights_coloured`): r_quality 0's.
  int colored_lights = 1;
  // r_dynamic: the moment's lights (a muzzle's flash, a rocket's glow, an explosion) light the
  // walls and the models; off, none do.
  bool dynamic = true;
  // gl_flashblend (Quake's own, shooters_edge/classic/flash_blend.hpp): each of the moment's lights
  // drawn as a glowing disc turned to the eye, the walls, doors and lifts left unlit by it (the
  // figures still take it). Either look.
  bool flash_blend = false;
  // r_powershells: a power's carrier wears a coloured shell (quad damage blue, the pentagram or
  // invulnerability red); r_itempulse: an item's light pulses as it lies. Quake II's own look:
  // on in it, off in Quake, which never drew them (each game's default its own: the
  // window's cvar layers). Either look.
  bool power_shells = false, item_pulse = false;
  // What shows over other players' heads (shooters_edge/classic/sign_switches.hpp): each game that
  // has the settings binds them in its own layer. Either look.
  SignSwitches overhead;
  // r_muzzleflash: the light a gun throws on the walls as it fires: 1 every gun's (the default),
  // 2 the others' alone (the own gun's flash still shows in the hand, unlit), 0 none. Either look.
  int muzzle_flash = 1;
  // r_waterwarp: the picture wobbles while the eye is under water (render/underwater.hpp's `warp`);
  // 0 it holds still. The view's own field and the held weapon never move with it.
  bool water_warp = true;
  // r_drawentities: the players, monsters, items and missiles drawn; 0 none of them, the map's
  // walls, doors and lifts alone (`drawn_models`). Either look.
  bool draw_entities = true;
  // cl_gibfilter: the pieces a body bursts into (each model flagged to bleed as it flies) not
  // drawn; cl_deadbodyfilter: a player's or a monster's body not drawn once it lies still (client/
  // figures/model_filters.hpp) (Quake II's cl_gibs 0 is cl_gibfilter 1). The game decides which
  // models those are; the switches are here. Either look.
  bool gib_filter = false, dead_body_filter = false;
  // cl_noglow (Quake II's own, over r_itempulse): 1 the items' light never pulses. Either look.
  bool no_glow = false;
  // Quake II's own effect switches (shooters_edge/classic/app/q2_fx_switches.hpp). Either look.
  ge::classic::Q2FxSwitches q2fx;
  // Quake III Arena's (shooters_edge/classic/app/q3_fx_switches.hpp). Either look.
  ge::classic::Q3FxSwitches q3fx;
  // The 3D view's share of the screen, percent, centred (Quake II's viewsize under 100: the
  // border is the 2D layer's to tile); 100 all of it.
  int view_size = 100;
  // The part of the window the 3D view is drawn in while a game's page shows the game going on in
  // it (GameScreen::view_box), pixels from the top left; `w` 0: `view_size`'s.
  struct ViewBox {
    int x = 0, y = 0, w = 0, h = 0;
  } view_box;
  // r_drawflame: the torches' and braziers' flames drawn; 0 none, nor their fire. Either look.
  bool draw_flame = true;
  // r_drawvweps (Quake II's spelling cl_vwep): a player drawn with the weapon he carries, where
  // the server names them (shooters_edge/classic/vweps.hpp; Quake II's carried weapons); 0 each
  // figure with its own plain gun. Either look, on in both games (the server decides whether there
  // are any).
  bool draw_vweps = true;
  // r_particles: the specks the effects throw (sparks, blood, smoke, trails, splashes); 0 none
  // thrown, the explosions' fire and the beams still drawn. Either look.
  bool particles = true;
  // r_particles_scale: how large the specks are (sparks, blood, a shot's and a nail's hits,
  // trails), a share of their own size; the smoke's puffs keep theirs. Bigger reads where a shot
  // lands with every enhancement off. Either look.
  double particle_scale = 1;
  // r_scale: the size the 3D picture is drawn at against the window's: 1, 0.5 or 0.25 (any other
  // value is taken to the nearest of them, render_step); under 1 it is drawn smaller and
  // upscaled to the window (the HUD stays sharp). Whole ratios only, so every drawn pixel covers
  // whole window pixels (2x2 or 4x4). Either look, but the classic look under vid_ref gl is always
  // drawn at the window's size, as the 3D-card renderers drew it.
  double render_scale = 1;
  // r_scale_smooth: under r_scale 1, 0 shows each drawn pixel as a crisp square of the
  // window's; 1 (the default) smooths the picture over time (TAA-U, r_scale_sharpen after it); 2
  // enlarges each frame on its own by the edge-adaptive upscale (FSR 1, render/wgsl/easu.wgsl)
  // and sharpens it, on every GPU; 3 rebuilds it over time as 1 does with the temporal FSR resolve
  // (render/taa.hpp: a sharper window, disocclusion, locks on thin bright detail) and sharpens it;
  // 4 rebuilds it by MetalFX's temporal scaler on Apple GPUs (render/metalfx.hpp), as 3 elsewhere.
  // At full size 1, 3 and 4 smooth the modern look's edges over time the same way (`resolves`).
  int scale_smooth = 1;
  // r_scale_sharpen: how much the smoothed upscale is sharpened by its contrast (the post pass's
  // CAS), 0..1, while r_scale_smooth is on (`resolves`); else nothing is. Either look.
  double scale_sharpen = 0.5;
  // scr_centertime: how long a centre message stays on the screen, s.
  double centre_time = 2;
  // v_blend: 0 the view never tinted (below).
  bool poly_blend = true;
  // r_fastsky: the sky in one colour, r_fastsky_color ("R G B", 0..255). Either look.
  bool fast_sky = false;
  // r_lightmap: 1 every solid face drawn a plain grey under its light, the light alone to see (over
  // r_drawflat). Either look.
  bool lightmap_only = false;
  // r_fullbright (a cheat: set only while sv_cheats is 1, never saved): every wall and floor drawn
  // as its texture is painted, with no light or shade. Either look.
  bool fullbright = false;
  // r_picmip: the map's textures drawn at a half (1), a quarter (2), an eighth (3) or a
  // sixteenth (4) of their detail, nearest; 0 their own. Either look.
  int picmip = 0;
  // vid_ref soft: the classic look drawn as the games' software renderers drew it: every texel lit
  // through the game's colourmap, its light stepped across the lightmap's blocks, the mip picked by
  // the face's distance, the picture in the game's 256 colours (bsp/app/bsp_draw.hpp's
  // Options::software). gl: as the 3D-card renderers drew it:
  // the textures filtered inside the nearest mip, each game's texel gamma and light rule (its
  // content row's gl_gamma, gl_light_gain, gl_light_cap), no texel lighting itself, no pull to the
  // palette (Options::gl_*). Any other word is soft.
  std::string vid_ref = "soft";
  bool software() const { return vid_ref != "gl"; }
  // r_fullbrightskins: how far the players are lifted toward full light wherever they stand (0 lit
  // as the floor under them, 1 fully lit and unshaded).
  double fullbright_skins = 0;
  // The screen's tint: v_contentblend (the water, slime or lava round the eye), v_damagecshift (a
  // hit's flash), v_quadcshift, v_pentcshift, v_suitcshift, v_ringcshift (each power's), 0..1
  // each, how much of it shows; v_cshiftpercent (0..100) all of them together. Either look.
  double content_blend = 1, damage_blend = 1, quad_blend = 1, pent_blend = 1, suit_blend = 1,
         ring_blend = 1, cshift_percent = 100;
  // v_damagecshift_frac: a hit's flash drawn as a frame round the view's edge this deep (a share
  // of its shorter side, 0..0.5), fading to nothing inward, so the middle stays clear; 0 flat over
  // the whole view, as Quake drew it (each game's own default: 0, Quake II's 0.2). Either look.
  double damage_frac = 0;
  // v_bonusflash: whether an item taken flashes the view gold. Either look.
  bool bonus_flash = true;
  // r_skyfog: the share of a map's fog laid over its sky, where the map's own `skyfog` does not
  // say (0..1, either look).
  double sky_fog = 0.5;
  // r_fog_density: how many times as thick as its map or its game made it a fog in the air is
  // (0 none .. 4), in the modern look.
  double fog_density = 1;
  // The `fog` command's words (density red green blue alpha bias) and how many times it was given:
  // drawn over the map's own fog when given since the world was made, so a new map is its own.
  std::string fog;
  // r_wateralpha: how opaque water is (0..1; 1 the default, solid), slime, lava and a teleporter's
  // face as well. A map's own `wateralpha` and kin hold for that map; a server that sets
  // `watervis` 0 keeps them solid (`liquid_alphas`).
  double water_alpha = 1;
  // r_water_clear: whether anything may be seen through a liquid's surface. 0: water, slime, lava
  // and a teleporter's face are solid in either look, whatever the map or r_wateralpha asks; the
  // modern look's water still ripples and mirrors, its slime and lava are the game's own surfaces.
  // 2: the same, but a face its map paints see-through stays so (Quake II's maps have some). 1: as
  // the map, r_wateralpha and the quality have it.
  int water_clear = 1;
  // r_water_under: what a swimmer sees of the room over the modern look's water. 1: all of it,
  // through the surface's window; 0: nothing, the surface closed from below, its waves mirroring
  // the water under it. A water nobody sees through (`water_clear`) is closed whatever this says.
  int water_under = 1;
  // r_mirrors: what the picture's mirrors show: 0 none, no floor, wet blood, liquid,
  // window or teleporter mirrors anything; 1 all that stands before them; 2 the level alone, no
  // player, item or shot and none of their light, so a mirror tells nothing a player does not
  // already see (`world_options`, `liquids_drawn`). The mirrors a map was made with stay.
  int mirrors = 1;
  // noskins: 0 each player drawn in their own skin (`skins/<name>.pcx`), 1 every player in the
  // figure's own skin (still in their colours), 2 as 0 with nothing fetched from a server;
  // baseskin: the skin of a player who names none or one the files lack; the `allskins` command's
  // one skin on every player ("": each their own); all_figures: the folder of the one figure
  // every player is drawn as (classic remix's `cr_player`, "": each their own).
  int noskins = 0;
  // Quake II's `cl_noskins`: 0 each their own figure, 1 every player the default figure, 2 the
  // default figure of each one's sex (a female figure's, else the male).
  int stock_figures = 0;
  // Quake II's `cl_nobob`: items the game marks to float stay still (no 5-unit rise and fall).
  bool items_still = false;
  // The models' ground shadows (Quake II's `gl_shadows`): 0 none, 1 under each animated model, 2
  // fading as it rises (the client's model_shadow.hpp).
  int model_shadows = 0;
  int fog_serial = 0;  // how many times the `fog` command was given (above)
  int fog_level = 0;   // and how many before the level drawn: it is in its own fog while they agree
  std::string base_skin = "base", all_skins, all_figures;
  // teamskin, enemyskin: every teammate's or every enemy's skin ("": their own); the teamcolor and
  // enemycolor commands' shirt and pants colours (-1: their own). A teammate shares your team
  // with teamplay on; with it off everyone is an enemy.
  std::string team_skin, enemy_skin;
  int team_top = -1, team_bottom = -1, enemy_top = -1, enemy_bottom = -1;
  double far_warm = 0;  // r_farland_warm: its air warmer (or colder) than its kind's, C
  // r_arrival: how strongly your own arrival (a spawn, a teleport's far end) touches the view's
  // edges in the modern look with r_warps on (render/post.hpp's arrival), 0 none.
  double arrival = 1;
  // r_bubbles_share: the share of the bubbles the game blows under water that is drawn, either
  // look (a map's air vents blow one a second each, a column of ten in the water at once).
  double bubbles_share = 0.3;
  // r_water_specks: the specks floating in the water seen from under it, a share of the pool
  // look's (render/underwater.hpp's `motes`); 0 by default: round a swimmer they read as bubbles.
  double water_specks = 0;
  // r_lerpmodels, r_lerpmove: the models' animation drawn between frames, and (in the window's own
  // game) their places between the server's states (client/figures/model_lerp.hpp); either look.
  bool lerp_models = true;
  int lerp_move =
      2;  // r_lerpmove: 0 each frame as sent, 1 straight between, 2 the speed carried on
  // cl_fakeshaft: how far the player's own lightning beam is turned from the server's line toward
  // where the view looks this frame (0: the server's line; 1: the view's, traced every frame, so
  // the beam and the marks it burns sweep with the mouse; shooters_edge's
  // client/held/own_beam.hpp). Either look.
  double fake_shaft = 1;
};
// Registers vid_classic, r_fx_lights, r_fx_glow, r_bloom_strength, r_lava_glow, r_lava_bright,
// r_slime_glow, r_slime_fumes, gamma, r_farland, r_farland_warm, r_skyname, r_skyfog, r_drawflat,
// r_drawflat_wall, r_drawflat_floor, r_fastsky, r_fastsky_color, r_lightmap, r_fullbright,
// r_dynamic, r_rocketlight, r_explosionlight, r_powerupglow, r_waterwarp, r_fullbrightskins,
// r_lerpmodels, r_lerpmove, r_arrival, cl_fakeshaft, cl_gibfilter, cl_deadbodyfilter,
// r_bubbles_share, r_water_specks, r_wateralpha and its kin, noskins, baseskin and the air's
// cvars over `picture` (it must outlive `con`), and the `fog` and `allskins` commands. Each cvar's
// default is the value `picture` holds now (a game's own; above).
void add_cvars(ge::console::Console& con, Picture& picture);
// Binds `spec` over `field`, its default the value `field` holds now: for a plugin that adds its
// own settings over the Picture (classic enhance's switches, enhance/app/look_cvars.hpp).
void bind_setting(ge::console::Cvars& cv, const ge::console::CvarSpec& spec, bool* field);
void bind_setting(ge::console::Cvars& cv, const ge::console::CvarSpec& spec, std::string* field);
// CE_ENABLED, once a frame: off, every classic-enhance switch in `picture.ce` reads off; turned on
// again, each reads its cvar in `cvars` again (what the player set meanwhile too). The switches'
// cvars themselves never change, so a saved config keeps every switch as the player set it.
void apply_enhance(Picture& picture, const ge::console::Cvars& cvars);
// The models a frame draws: `placed` itself, or none with r_drawentities 0.
template <class T>
std::span<const T> drawn_models(const Picture& picture, std::span<const T> placed) {
  return picture.draw_entities ? placed : std::span<const T>{};
}
// Whether the map's textures are drawn crisp in `look` under r_texturemode: its first filter
// (NEAREST or LINEAR, any case, the GL_ prefix optional), else the look's own (classic crisp).
bool crisp_textures(const Picture& picture, Look look);
// Whether `picture` draws the light of a map of `family` in its colours (r_colored_lights): 0
// never, 1 always, 2 as the game's own renderer first drew it: Quake's grey, or coloured by the
// .lit it loads (r_loadlit); Quake II's software renderer grey, its 3D-card renderer coloured;
// Quake III Arena's coloured.
bool lights_coloured(const Picture& picture, ge::bsp::Family family);

// r_lightmap's faces: a middle grey (sRGB), so the light reads as it falls, neither burnt white
// nor lost in the dark.
inline constexpr double kLightmapGrey = 0.5;
// The rows of the palette a player's colour can name (0..13).
inline constexpr int kColourRows = 14;
// A teamcolor or enemycolor command's words: "off" (-1, -1), one colour for both, or top and
// bottom, each clamped to 0..kColourRows - 1; false (nothing changed) for anything else.
bool parse_forced_colours(std::string_view top, std::string_view bottom, int* out_top,
                          int* out_bottom);
// The look vid_classic picks: classic at 1, else modern.
Look look_of(const Picture& picture);
// Whether a world made in `picture` is read as the 3D card held it (the classic look under vid_ref
// gl): the skins and sprites in its palette, a second set of the walls' mips.
inline bool read_for_gl(const Picture& picture) {
  return look_of(picture) == Look::classic && !picture.software();
}

// The stops as the player set them: each switch, then its level (a word it does
// not know: high).
Stops custom_stops(const Picture& picture);
// Whether the picture's lights throw the figures' own shadows: the modern look with r_shadows_live
// on (at low only the lamps' own light, r_living, or rays do). A game's older shadow under a
// figure, a round blob or a flat shape, is then left out: never both.
bool figures_cast(const Picture& picture);
// The world renderer's options in `look`, over `base` (the game's other settings), at `stops`
// (the shadows' and the skies' parts: the casters, the capsules, the pack's sky); the second at
// the picture's own `custom_stops`.
ge::bsp::app::Options world_options(Look look, ge::bsp::app::Options base, const Picture& picture,
                                    const Stops& stops);
ge::bsp::app::Options world_options(Look look, ge::bsp::app::Options base = {},
                                    const Picture& picture = {});
// SEE-THROUGH LIQUIDS: how opaque water, slime, lava and a teleporter's face are drawn (`out`, the
// renderer's Options::liquid_alpha): the map's own (`map`, the worldspawn's `wateralpha`,
// `slimealpha`, `lavaalpha`, `telealpha`; below 0 where it has none), else the player's cvars,
// slime, lava and teleporters falling back to water's; all solid (1) when the server does not
// allow it (`allowed`). Each is clamped to 0..1.
void liquid_alphas(const Picture& picture, const double map[4], bool allowed, double out[4]);
// The classic-enhance switches a frame of `picture` draws by: its own, with the modern liquids off
// where the player's settings leave them nothing to show: slime and lava unless r_water_clear is 1,
// the water under r_mirrors 0 (its surface always mirrors something of the room).
ge::classic::Switches liquids_drawn(const Picture& picture);
// Whether the mirrors show the level alone (r_mirrors 2).
constexpr bool mirrors_level(const Picture& picture) { return picture.mirrors == 2; }
// The map's own liquid alphas off its worldspawn's keys (below 0 where it has none).
void map_liquid_alphas(const ge::bsp::Map& map, double out[4]);
// Whether a server's info allows see-through liquids: not when it sets `watervis` to 0.
bool watervis_allowed(const std::vector<std::pair<std::string, std::string>>& serverinfo);
// How bright a server's info lets a player light the others (r_fullbrightskins), 0..1: its
// `fbskins`; without one fully, and not at all in Team Fortress, whose spies must pass.
double fullbright_allowed(const std::vector<std::pair<std::string, std::string>>& serverinfo);
// THE SKIES' STOPS: the map's cloud layer marched through the sky faces from medium up (off, the
// pack's own sky fills them: nothing for a cloud to show in), the far land at high alone.
constexpr bool cloud_at(Stop skies) { return skies >= Stop::medium; }
constexpr bool far_land_at(Stop skies) { return skies == Stop::high; }
// The glowing particles' share of their light in `look` (render/particles.hpp's
// ParticleSettings::glow): the modern's exposure and bloom would blow the sparks out at full, so
// it takes r_fx_glow.
double effects_glow(Look look, const Picture& picture = {});
// The post pass's settings in `look`.
ge::render::PostSettings post_settings(Look look, const Picture& picture = {});
// The share of the window a side the 3D picture is drawn at: r_scale taken to the nearest of 1,
// 0.5 and 0.25 (the halfway points by ratio, 0.71 and 0.35).
double render_step(const Picture& picture);
// Whether the 3D picture goes through the resolve before it is shown: drawn smaller than the
// window, or at its full size in the modern look with its edges smoothed over time (r_scale_smooth
// 1, 3, 4). `look` is the one being drawn: a world keeps the look it was read for until it is made
// again, whatever the picture asks for meanwhile.
bool resolves(const Picture& picture, Look look);
inline bool resolves(const Picture& picture) { return resolves(picture, look_of(picture)); }
// The sharpen's strength this frame: r_scale_sharpen while the picture is upscaled smoothed
// (r_scale under 1, r_scale_smooth 1), else 0 (off). A window that upscales compiles the sharpen
// into its post pass and sets this strength live.
double upscale_sharpen(const Picture& picture, Look look);
inline double upscale_sharpen(const Picture& picture) {
  return upscale_sharpen(picture, look_of(picture));
}
// The maps' light's scale over the default (`light_intensity` x `light_modulate` / 2): 1 at the
// defaults.
double light_scale(const Picture& picture);
// The models' light over the brightness the world's options give them in `look`: Quake II's
// r_modulate laid on twice (its models' light counted twice); in the modern look, whose models
// already take the world's brightness, over the world's modulate. 1 at the defaults and in every
// other game.
double model_light(const Picture& picture, Look look);
// The classic grade: every entry the nearest (in sRGB) of `palette`'s colours (768 bytes, RGB), in
// render/post.hpp's `identity_grade` layout. An empty palette gives the identity.
std::vector<float> palette_grade(std::span<const uint8_t> palette);
// The grade `table` brightened by `gamma` (each entry raised to it: 1 unchanged, 0.5 brighter),
// after the palette's pick, so the classic look keeps its 256 colours' choice and is lit like the
// classic game's own brightness slider.
std::vector<float> gamma_grade(std::vector<float> table, double gamma);

}  // namespace ge::classic::look
