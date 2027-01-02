// THE BSP RENDERER (r_bspmode): a classic map (draw_data.hpp's `Scene`) drawn into a frame's
// targets by one of two paths, picked per frame:
//
// - CLASSIC: the map as it was made to look: its textures times its lightmaps, its liquids as
//   their own warped textures and its sky faces as the sky texture's two scrolling layers.
// - V2: the same surfaces under the engine's world: the sky faces show our sky and clouds (they
//   write a mask, and a fix-up pass gives their pixels the cleared depth the sky pass draws
//   over); the liquids are bodies of our water, lava and slime (bsp_liquids.hpp), not drawn here;
//   and the light is the lightmaps' or REAL-TIME: the map's light entities as point lights (each
//   one's flicker, `shadowed` of them with a cube of depth: the nearest in the eye's potentially
//   visible set first, then the nearest of the rest), the lava's glow as lights over
//   it, the sun through the sky faces with its own shadow map, the sky's light by how open a
//   point is overhead, and the glowing texels. The shadow maps are KEPT: the world they see
//   stands still, so a light's cube is drawn when it takes a slot (and only then) and an
//   orthographic map when its camera moves; every `prepare_bsp` is followed by its `encode_bsp`
//   (or `encode_bsp_shadows` alone), which draws what the prepare found stale. A frame draws at
//   most `Options::fresh_cubes` new cubes (a light past the budget waits a frame or more
//   unshadowed; a map's first frame draws them all unless `first_all` is off), the slots are
//   reused least recently first, and a dynamic light (it moves or goes out) casts no shadow.
//
// - THE RELIEF (v2, `Options::relief`): a scene with a surface atlas (draw_data.hpp's
//   `Scene::surface`: an enhanced texture's normal, height and roughness) is lit texel by texel,
//   its highlights by its roughness, and its height marched into along the eye's ray (parallax).
//
// THE WORLD'S PIPELINES, A SET A LOOK (`WorldLook`; bsp.wgsl's entries): the modern look
// ("bsp.draw.lit" lit in real time; "bsp.draw" by its lightmaps or the rebake, over the depth
// "bsp.draw.depth" drew first, with "bsp.draw.live" for the faces the rebake never reached), the
// same again with r_raytrace's walks in it ("+rays"), the GL look ("bsp.draw.gl")
// and the software look ("bsp.draw.soft"), each with its see-through pass's (".liquids"). Each is
// compiled from the code of its own look alone, so a look added to the shader grows no other
// look's pipeline; a frame takes the set its staged uniforms ask for (`world_look`).
//
// A LOAD MAKES THE SETS IT IS ASKED FOR (`create_bsp`'s `looks`: `kLooksModern`, `kLooksGl`,
// `kLooksSoft`, `kLooksRays`, or every one): a game that knows the look in force asks for that one
// alone, so a map's load compiles that look's pipelines and no other's. Another look is a
// load step, never a frame's (`gpu::begin_load`, `add_world_looks`, the set's `finish`,
// `gpu::end_load`); a frame staged for a set that was not made draws no world and says so once.
//
// ON A NARROW DEVICE (a browser's) the modern look is drawn by leaner shaders: `BspDraw::narrow`.
//
// The passes, in a frame's order: "bsp.shadows" (v2 with lights: the stale maps, timed
// as one), with r_cull "bsp.cull", "bsp.ids" (the software look's face numbers, when it picks a
// mip a face), then "bsp" (the modern look with the figures' shadows over the lightmaps:
// "bsp.figures.at", "bsp.figures.half" and "bsp.figures" first, "bsp" over their depth:
// BspDraw::figure_at); then "bsp.liquids"
// (only with a see-through liquid: `Options::liquid_alpha`); then "bsp.sky" (v2); then the caller's
// sky, clouds, water and liquids over the frame's targets. A game that draws models or flames
// moves "bsp.liquids" after them (`encode_bsp_over`), so they are seen through it, not over it.
//
// ge:summary The BSP renderer: classic or v2 (our sky, our liquids, real-time lights and shadows)
// ge:keywords bsp brush render renderer r_bspmode classic v2 lightmap point-light cube-shadow
// ge:keywords sun-shadow sky-mask flicker lava-light
// ge:keywords set_movers movers moving-brush-models doors plats
// ge:keywords relief normal-map parallax-occlusion roughness specular ggx surface-atlas
// ge:keywords shadow-cache shadow-slot fresh_slots fresh_cubes shadow-budget shadow-hitch
// ge:keywords encode_bsp_shadows first_all warm-up shadow-pick shadow-pop pvs-shadows
// ge:keywords see-through-liquids liquid_alpha wateralpha transparent-water bsp-liquids
// ge:keywords r_lightmap r_fastsky flat-colours wall_colour floor_colour sky_colour
// ge:keywords world_entries world_look world_shader pipeline-a-look entry-point shader-cut
// ge:skill bsp render
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bake/trace.hpp"
#include "bsp/app/bsp_cull.hpp"
#include "bsp/app/casters.hpp"
#include "bsp/app/cube_faces.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/app/light_grid.hpp"
#include "bsp/app/light_pick.hpp"
#include "gpu/device.hpp"
#include "gpu/frame_gate.hpp"
#include "gpu/pipeline.hpp"
#include "render/flame.hpp"
#include "render/frame.hpp"
#include "render/trace.hpp"
#include "render/virtual_texture.hpp"

namespace ge::bsp::app {

// The lights that cast shadows at most (Options::shadowed, a cube each kept in its slot).
inline constexpr int kMaxShadowedLights = kMaxCubeSlots;

enum class Mode : uint8_t { classic, v2 };
enum class Lighting : uint8_t { lightmaps, lights, rebaked };
// A set of the world's pipelines (the header's THE WORLD'S PIPELINES).
enum class WorldLook : uint8_t { lit, modern, gl, soft };
inline constexpr size_t kWorldLooks = 4;
// "classic" or "v2"; false for any other word.
bool parse_mode(std::string_view word, Mode* out);

// Options::dlight_falloff's distances, m: 51.2 and 64 of a classic map's units.
inline constexpr double kDlightSoftM = 1.28, kDlightHardM = 1.6;

struct Options {
  Mode mode = Mode::v2;  // the renderer for BSP maps; classic stays selectable (r_bspmode)
  Lighting lighting = Lighting::lights;
  double ambient = 0.015;   // the light every face gets, the lightmaps' units
  double brightness = 2.0;  // a lightmap's 1 against a white face under the open day
  // The classic look's light (Mode::classic): a face shows its painted colour times its luxel /
  // 128 times `classic_light`, in the display's values, clipped at white; `classic_lift` is added
  // to every luxel first (0 .. 1 of the lightmap's range). 1 and 0: the maps as lit.
  double classic_light = 1;
  double classic_lift = 0;
  // THE SOFTWARE LOOK (Mode::classic, the scene's palette indices and colourmap set:
  // draw_data.hpp's Scene::palette_indices and Scene::colormap): each texel lit as the classic
  // software renderers light it. A face's light is worked out per luxel in 8.8 fixed point (each
  // style's byte times its level: a style's letter past 'a' times `software_step`; the dynamic
  // lights added), turned into one of the colourmap's 64 rows ((255 * 256 - light) >> 2, at least
  // 64, its high byte), stepped across each 16-texel block between the four luxels at its corners
  // as the renderers' fixed-point blocks step it, and the texel's palette index read through that
  // row: the picture holds only the game's 256 colours. `software_brightest`: a luxel's light is
  // the brightest of its three colours, a tie going to the blue one (Quake II's software renderer:
  // its maps' light is coloured, its picture's is not); else their mean (grey light gives its own
  // value).
  bool software = false;
  int software_step = 22;  // Quake's: 'm' (normal) 264; Quake II's is 32 ('m' 384)
  bool software_brightest = false;
  // The view's size in pixels, for the software look's mip: each face's level by how many pixels
  // a texel spans where the face, clipped to the view, comes nearest the eye (0: the classic mip,
  // the pixel's own footprint).
  uint32_t software_view[2] = {0, 0};
  // THE GL LOOK (Mode::classic, `software` off): the classic look as the games' 3D-card renderers
  // drew it. `gl_mip_nearest`: the filtered textures read from the one mip nearest the pixel's
  // footprint, bilinear inside it, never blended with the next (GL_LINEAR_MIPMAP_NEAREST), with no
  // taps along a slant. `gl_gamma`: each texel's colour, in the display's values, raised to this
  // power over the palette's 256 steps before it is filtered ((c + 1) / 256 to the power, rounded
  // to a step; 1 unchanged: below 1 brighter). `gl_light_gain` times the light of a luxel and
  // `gl_light_cap` its most (0 none: as bright as the map makes it), each luxel clipped before it
  // is blended with its neighbours as a lightmap texture is. `gl_glow` false: no texel lights
  // itself (every texel under the map's light).
  bool gl_mip_nearest = false;
  // The clock the GL look scrolls a two-layer sky and ripples a liquid on, seconds (under 0: the
  // view's time): Quake's 3D-card renderer ran both on the program's clock, not the level's.
  double wave_clock = -1;
  double gl_gamma = 1;
  double gl_light_gain = 1;
  double gl_light_cap = 0;
  // `gl_intensity`: the texture's prescale (0 or 1 none). The light's faces see each texel
  // brightened by it and clipped at white; a warped or see-through face, drawn unlit, takes it back
  // (the texel times it, clipped, then divided by it), so its brightest texels dim to the cap's.
  double gl_intensity = 0;
  bool gl_glow = true;
  double strength = 1;          // the point lights' strength against the classic's
  double dynamic_strength = 1;  // the dynamic lights' (set_dynamic_lights) against the classic's
  // The lights that cast shadows: the cubes kept (light_pick.hpp). Every map light a frame draws
  // casts one; one with no cube yet waits dark and fades in over `light_fade_s` once it has one.
  // 0: none casts, every light shines unshadowed.
  int shadowed = kMaxShadowedLights;
  double light_fade_s = 0.25;
  // A map's light near it softened over this share of its half reach (0: over its source's size
  // alone). Its inverse square matches the classic's straight fall-off at the half reach, but the
  // classic's light is at most twice that at the light, where the square's grows without end: a
  // wall a hand's breadth from a lamp lit dozens of times its half-reach light reads as a white
  // disc. Softened so, its light near it stays a few times the half reach's (0.4: about six).
  double near_soft = 0;
  // THE MOVING CASTERS' SHADOWS (the caster cubes and capsules below; a game's quality stop):
  // how many of the shadowed lights get a cube of the casters a frame (0 .. kCasterLights; 0
  // none, and no sun's tile of them either), their edges soft by the light's size (PCSS: a
  // blocker search and a disc of taps) or hard (one 2 x 2 compare), and whether the capsules
  // shadow the lights with no cube. Each is the uniforms' and the passes' counts: no pipeline.
  int caster_lights = kDefaultCasterLights;
  // THE LIGHTS ROUND THE EYE OVER THE LIGHTMAPS (lightmap_shadows): how many of the map's nearest
  // lights are picked to find the casters' lights among (the farthest left out first), each a
  // kept cube of the walls; about twice caster_lights, so the cubes find the lights that light
  // the figures most.
  int overlay_lights = 16;
  // THE MOVING LIGHTS' SHADOWS: how many of the frame's dynamic lights cast the walls' shadows,
  // each a cube drawn afresh every frame (six passes of the world's casters): the nearest (over
  // the lightmaps any of them; lit in real time those that ask, DynamicLight::casts). 0: none,
  // every dynamic light unshadowed, as the classic's.
  int moving_casters = 0;
  bool soft_casters = true;
  bool capsules = true;
  // Which lights throw a figure's shadow: false those whose source the player can see alone
  // (draw_data.hpp's PointLight::seen: a flame, a globe, a lamp at its glowing fitting; and the
  // dynamic lights), so no shadow falls from a fill light hanging unseen in the air, nor from a
  // pool's glow, and the light bounced round the room is never shadowed by him; a teleporter's
  // light is seen (its panel glows), so he throws a shadow standing before one.
  // True: every light's, and the bounce dimmed by the share of their light he hides (the look
  // before). The walls' own shadows are every shadowed light's either way: they keep its light in
  // its room, as the map's own lightmaps do.
  bool fill_shadows = false;
  // THE REAL SOURCES (r_light_sources; draw_data.hpp's sort_scene_lights sorts the lights once a
  // map): 0 every map light as the map placed it, each throwing figures' shadows as above; 1 or 2
  // only a light at a source the player can see (a lamp, the sky, a glowing pool) throws one, and
  // over the lightmaps a fill light is not offered for a cube at all (2: the scene's fill lights
  // were handed to their nearest sources when it was read, so far fewer are left as fills).
  int light_sources = 0;
  // THE FIGURES' SHADOWS ON THE LIGHTMAPS (v2 under `Lighting::lightmaps` or `rebaked`,
  // r_shadows_live on a map lit by its own light): the map's nearest `overlay_lights` lights are
  // picked as the real-time lights would be, their walls' cubes and the moving casters' drawn, and
  // each face's lightmap is dimmed by the share of those lights' light the casters hide there. The
  // light stays the map's own; only the figures' shadows are added to it.
  bool lightmap_shadows = false;
  // V2'S LIGHT MULTIPLIED AS THE CLASSIC GAMES MULTIPLIED IT: a face's painted colour times its
  // light in the display's values (the lightmaps', the rebake's and the real-time lights' alike),
  // so a map made for that keeps its contrast: dark between its lamps, bright under them. False:
  // multiplied as light is, which shows the same map flatter and brighter. With
  // `software_brightest` (a game whose own renderer showed coloured light as grey at its
  // brightest colour's level) the light keeps its colour at that brightness. `painted_gain`: the
  // light times this first (a game whose renderer showed a light style's normal level brighter
  // than a luxel's own value).
  bool painted_light = false;
  double painted_gain = 1;
  // REFLECTIONS (r_reflections): the scene kept a frame (render/mirror.hpp) mirrored in the solid
  // faces by their gloss (the relief's roughness, else a polished stone's), at this strength; 0
  // none. The frame group must bind the kept scene.
  double reflections = 0;
  // The map drawn again for a mirror (bsp_views.hpp's water views, the room probe, the glass's kept
  // rooms) shows none of the moment's lights: a rocket's or a carried power's glow in a pool would
  // tell of what is out of view. The caller keeps the kept scene to the map alone.
  bool mirror_level = false;
  // AMBIENT OCCLUSION over the frame (render/ao.hpp, applied after the map and its models are
  // drawn: `encode_ao_apply`): the share of the light a closed corner loses, 0 none (the pass not
  // run), and how far a surface still shades another, m. Read by the frame that draws the map.
  double ao = 0, ao_radius_m = 1.2;
  // Under the living light, whose own light already knows the corners, `ao` is 0 and this holds
  // its share: the light a figure keeps off the ground by it (ground_shades.hpp), 0 none.
  double ground_shade = 0;
  // THE SHADOWS IN THE MAP DRAWN AGAIN FOR ITS WATER (bsp_views.hpp: the mirror, the view up):
  // 2 as the frame's own, 1 the walls' kept cubes alone, 0 none. The views draw no model, so a
  // figure's shadow there would be cast by nothing: 1 by default (the same price as 2, measured
  // on the M3 Max at 1440p: the shadows' lookups are not what the mirror costs).
  int view_shadows = 1;
  // The cubes drawn a frame at most for lights new to the shadowed few (each one a pass of
  // the faces in its reach); the rest wait their turn unshadowed. 0 draws none new. The map's first
  // frame that shadows (no cube drawn yet: its first, or the first after frames that cast none, a
  // classic look's) draws every cube whatever this says (it is the load's), unless `first_all` is
  // off: a window that warms a new map's world up offscreen over a few frames before it shows it
  // (shadows_waiting says when every cube is in). `fresh_cube_budget` decides.
  int fresh_cubes = 2;
  bool first_all = true;
  int most = kMaxFrameLights;  // the lights a frame draws at most (light_pick.hpp)
  bool lava_lights = true;     // the lava's glow lights the walls round it
  double lava_glow = 1;        // that glow's strength, 0 none
  double slime_glow = 1;       // the slime's faint green glow on the walls round it, 0 none
  double lava_bright = 1;      // the lava's own glow, a share of the map's rows' (bsp_liquids.hpp)
  double slime_fumes = 1;      // how high the slime's fumes stand, a share of the rows', 0 none
  double fire_glow = 1;  // the flames' own brightness, a share of kFireGlow's (bsp_flames.hpp)
  double fire_pace = kFirePace;   // how fast the fires puff, 1 a real fire's (draw_data.hpp)
  double water_pace = kPoolPace;  // how fast the pools move, 1 a real water's (draw_data.hpp)
  // The specks suspended in the water seen from under it (render/underwater.hpp's `motes`), a
  // share of the look's own: 0 none, 1 as the look has them.
  double water_specks = 1;
  // The picture's wobble seen from under the water (render/underwater.hpp's `warp`): the look's
  // own, or none.
  bool water_warp = true;
  // The glowing texels' light under the real-time lights (a window's, a lamp's panel), a share of
  // a white face's as the map lights it (the classic's fullbright: 1; the lightmaps' paths keep 1).
  double glow = 1;
  // r_raytrace: the real-time lights' shadows found by rays through the map's own faces and the
  // moving figures' capsules (BspDraw::trace) in place of the shadow cubes: 0 off, 1 on (every
  // light casts, and the lightmaps' lights shadow the figures and the map alike); 2 the shiny
  // floors' reflections traced too; 3 the moving lights' light bounced off the walls they strike
  // as well (world_rays.hpp's bounce_points). `raytrace_rays` rays a pixel a light, aimed over the
  // light's disc, so a big source's edge is soft.
  int raytrace = 0;
  int raytrace_rays = 2;
  // The moving lights' traced shadows at half the screen's size, smoothed over the frames
  // (BspDraw::rays), or traced where each pixel is shaded (false).
  bool raytrace_half = false;
  // r_living: the solid faces lit by the map's living light (bsp_living.hpp) once it is worked
  // out, in place of the lightmaps, how bright its light is shown (1: the frame's white), and how
  // far the eye opens in the dark (render/relight.hpp's RelightSettings::dark).
  bool living = false;
  double living_bright = 1, living_dark = 0;
  // How much light its sky gives as the map's lamp (bsp_sky.hpp's sky_lamp_spec); 0 leaves it as it
  // was the frame before, for a frame drawn under another sky than the light shown is for.
  double living_sky = 60;
  // Under it, how many lamps a figure takes the light of (its shadows, RelightSettings'
  // `pairs_a_figure`): the ones that light it most; 0, it casts none.
  int living_shades = 3;
  // LIGHT ACROSS WATER (render/wgsl/through_water.wgsl; the lit looks): the pools whose surface
  // bends the real-time lights' paths, kShadowPools at most: a light over one lights its floor
  // along the bent path (the figures' shadows there where the bent rays put them, wobbling with the
  // ripples; its light through by Fresnel, the surface's lens and the water's extinction), and a
  // light under one lights the room over it so (its light out through the cone, a web of caustics
  // on the ceiling). None: every light's path straight, as before.
  struct Pool {
    double box[4] = {0, 0, 0, 0};  // world m: x0, z0, x1, z1
    double level = 0;              // world m
    double extinction = 0;         // 1/m: the light's own fall in the water
    double chop = 0;               // rad: the ripples' slope (0 a still surface)
  };
  std::vector<Pool> pools;
  bool portal_lights = true;  // each teleporter's panel lights its room with a slow pulse
  // A teleporter's face drawn as a shimmering field (v2); off: its own warped picture, as the
  // classic draws it (r_teleports).
  bool teleport_field = true;
  // The field lit by the light on the floor in front of it (draw_data.hpp's `tele_lit`), as the
  // room lights a painted face; off: lit full (r_teleports_lit).
  bool teleport_lit = true;
  // This frame a teleporter's panel shows the other side (r_teleports_view, tele_view.hpp): its
  // faces read the view's picture `set_tele_window` gave, texel for pixel (v2). Set only on a
  // frame whose view is drawn.
  bool teleport_view = false;
  // This frame the teleporters' faces are drawn by another as standing water (bsp_glass.hpp): none
  // is drawn here, in any pass, and what lies behind them is (v2).
  bool teleport_water = false;
  // A large flame's light as a bonfire's or a lantern's (bsp_flames.hpp, r_bonfires): from higher
  // up, softer and brighter (`fire_light_gain`).
  bool bonfires = false;
  // r_flicker: the flames' lights waver with their puffs and the light styles glide from step to
  // step; off, a flame's light is steady at its mean and the styles step ten times a second.
  bool flicker = true;
  // The sky faces as the pack's own scrolling sky under v2 too (r_skies off): they write their
  // depth and no mask, so our sky and clouds do not fill them; the rooms keep our sky's light.
  bool pack_sky = false;
  // r_texfilter: the map's textures filtered (between texels, between mip levels and along a
  // surface seen at a slant) or CRISP, each texel a square as the classic look draws them.
  bool crisp = false;
  // The classic mode's textures filtered as v2 filters them (its own are always crisp, whatever
  // `crisp` says): a player's choice over the classic look.
  bool classic_filtered = false;
  // r_picmip: the map's textures drawn from this mip at the nearest (0 their own detail; each
  // step halves it), as a texture that many times smaller would be. Either mode.
  int picmip = 0;
  // The most taps along a slanted surface's long axis when the textures are filtered (1 none: a
  // pixel's footprint read at its long axis's mip; 16 the most). Either mode.
  int anisotropy = 4;
  // The solid faces' textures alone (never the liquids, the sky, the models or the light): how
  // much of their colour shows (1 as painted, 0 grey by its luminance) and then inverted, a
  // negative. Either mode.
  double saturation = 1;
  bool invert = false;
  // The map's sky box read sharp, each texel a square (else smoothed). Either mode.
  bool crisp_sky = false;
  // The light's colour: how much of it shows (1 as made, 0 a grey of its brightest channel, as
  // bright as the software renderers showed a coloured light): the lightmaps' and the rebake's, the
  // map's lights and the dynamic ones added to them (r_colored_lights).
  double lightmap_saturation = 1;
  // The light styles glided linearly from each letter to the next (draw_data.hpp's
  // `style_level_lerped`), else stepped (or, under v2's `flicker`, eased).
  bool lerp_styles = false;
  // The dynamic lights' edge on the lightmaps: 0 a straight fall to nothing at its radius; 1 the
  // same to nothing kDlightSoftM short of it; 2 its light (radius - distance) cut off where that
  // falls under kDlightHardM, a hard edge.
  int dlight_falloff = 0;
  // r_fullbright: every solid face drawn as its texture is painted, with no light or shade on it
  // (the lightmaps, the lights, the sun and the shadows all left out). Either mode.
  bool fullbright = false;
  // The map without the light laid on it: every solid face drawn under this one light, the
  // lightmaps' units (what a white lightmap shows as in the map's game: 1 its texture as painted,
  // 2 twice as bright), nothing else lighting or shading it; 0 the map's own light. V2; over
  // `fullbright`. A map's picture by its materials: MaterialView::unlit.
  double unlit = 0;
  // r_minlight: the light no face falls below, the lightmaps' units, as a soft floor
  // (sqrt(e^2 + m^2)): a dark room comes up to about `minlight`, a lit one keeps its light.
  double minlight = 0.3;
  // r_bounce: the share of the map's baked light added to the real-time lights as the light
  // bounced round the room (the lightmaps as light probes: the room's own light, not flat grey).
  double bounce = 0.35;
  // The rebake's bounce in its place (a scene with a rebake, `attach_rebake`): the room's light
  // bounced off its walls, worked out with the direct light left out, added at its full strength
  // under the real-time lights; the faces it does not cover keep the baked light's share.
  bool rebake_bounce = false;
  // r_skylight: the sky through the sky faces against the rooms, and its light in them (the
  // sun's and the open sky's): 1 our sky as it is, under 1 dimmer (a dusk's against torch-lit
  // halls), times `sky_tint` (each channel's share, a tint toward the map's own sky).
  double sky_light = 1;
  double sky_tint[3] = {1, 1, 1};
  // The sky as SEEN through the sky faces against the rooms, over r_skylight's share and with no
  // light in the rooms: over 1 a night sky lifted so its moonlit cloud reads to an eye adapted to
  // the torch-lit halls (bsp_sky.hpp's classic night), as a photograph's window is.
  double sky_seen = 1;
  // How many times brighter the liquids' own light stands than set, for the hour (bsp_sky.hpp's
  // `own_light_gain`); 0: worked out from the view's sun.
  double own_light = 0;
  // r_bump: the relief the rebaked lighting reads off each texture's luminance, m from black to
  // white (0: flat faces). Only `Lighting::rebaked` draws it.
  double bump = 0.012;
  // THE RELIEF (v2, a scene with a surface atlas: draw_data.hpp's Scene::surface, classic-enhance's
  // normal, height and roughness maps): each texel's own normal (its tilt times `relief_strength`)
  // lights it under every light, the sun and the sky; its roughness gives each point light a
  // highlight (`specular` its strength, 0 none; none off the sun, which on the classic's dark
  // painted walls reads as foil); its height is a depth the texture is marched into along the eye's
  // ray (parallax occlusion, `parallax` m from the top to the deepest, 0 none, drawn within
  // `parallax_reach` m of the eye and faded out before it) and a shade in its crevices. Off, or a
  // scene with no surface atlas: flat faces, drawn as before.
  bool relief = true;
  double relief_strength = 0.8;  // the normal maps' tilt against as baked (1)
  double specular = 0.35;
  double parallax = 0.03;
  double parallax_reach = 10;
  // r_cull: the world's faces culled by the eye's potentially visible set and the frustum
  // (bsp_cull.hpp); off draws every face.
  bool cull = true;
  // r_novis's opposite: the cull's first step, the potentially visible set; off, every face goes
  // on to the frustum (a map whose visibility is not conservative).
  bool pvs = true;
  // The cull's reference (labs): every face it would test is drawn but the flat solid faces turned
  // away from the eye, so a picture with the whole cull shows what the cull lost and nothing else.
  bool cull_facing_only = false;
  // r_nocull: the cull's frustum left out (the set still decides, unless `pvs` is off). r_drawworld
  // 0 (`no_world`): the world's own faces and sky not drawn; the brush models (doors, lifts) still
  // are. Both need `cull`.
  bool no_frustum = false;
  bool no_world = false;
  // v2 leaves the liquids' faces to the engine's water and liquid passes; these draw a kind's
  // faces warped as the classic does instead (a game whose pass for that kind is switched off).
  bool warped_water = false, warped_slime = false, warped_lava = false;
  // SEE-THROUGH LIQUIDS: how opaque the liquids' faces drawn here are: water (and a warped face
  // not named for a liquid), slime, lava, a teleporter's. Under 1, that kind is drawn after the
  // world in "bsp.liquids", blended over it and testing the depth without writing it (what lies
  // behind shows through, the near side's own fog on it); at 0 or under, not at all. With any
  // under 1, the cull's potentially visible set is left out (`pvs`): a map's visibility was
  // rarely made to see through its water, and the frustum still culls.
  double liquid_alpha[4] = {1, 1, 1, 1};
  // A LIQUID FACE'S OWN OPACITY: a kind at 1 above drawn with the world where its faces are whole
  // and in "bsp.liquids" where its map marks a face a third or two thirds opaque (draw_data.hpp's
  // DrawVertex, `lm`), at that (Quake II's see-through water); the classic mode's alone.
  bool face_alpha = false;
  // FLAT COLOURS (r_lightmap, r_fastsky): the solid faces drawn in one colour each in place of
  // their textures, still under their light: a floor (a face whose normal points up, within 45
  // degrees of straight up) in `floor_colour`, every other face (walls and ceilings) in
  // `wall_colour`, each when its switch is on; and the sky faces in `sky_colour`, with no sky
  // texture, sky box or our sky behind them. Colours are sRGB, 0..1. The liquids keep theirs.
  bool flat_walls = false, flat_floors = false, fast_sky = false;
  double wall_colour[3] = {0.5, 0.5, 0.5};
  double floor_colour[3] = {0.5, 0.5, 0.5};
  double sky_colour[3] = {0.3, 0.3, 0.3};
  // The sky the map plays itself once the frame is drawn (its materials' stages): the water's
  // mirror and the room probe, which never see it, show `sky_colour` where it would be, not the
  // engine's own sky.
  bool sky_played = false;
  // The sky stands behind everything the map's visibility lets through: a wall past a sky face is
  // seen in front of the sky, as a game that drew its sky last showed it (Quake II; Quake's own sky
  // faces hide what is behind them). The frame's own view alone, under `cull` and `pvs`: with no
  // visibility to go by, rooms far past the sky would show. Either mode.
  bool sky_behind = false;
  // The sun's map drawn for the area fog's light (bsp_fog.hpp) even with the lightmaps' light.
  bool fog_sun = false;
  // The frame has no fog in its air (`air_is_clear` of its block), so the solid faces are drawn
  // without the fog's code. False draws the same picture, slower.
  bool clear_air = false;
  // THE SKY IN REAL TIME over the rebaked light (r_light_sources 2): the key light (the sun, or
  // the moon at night) through the sky faces with its shadow map, dimmed as the clouds pass over
  // it, and the open sky's light by how open a point is overhead, added at this share (0 none)
  // to the map's own. A room under a sky opening brightens; one that sees no sky is unchanged.
  double sky_sun = 0;
  // A LEVEL SEEN FROM ABOVE (engine/overview/fly.hpp's dive, an eye outside the level): every
  // face seen from behind left out, so the ceilings, the roofs' undersides and the sky faces over
  // the rooms let the floors show, as the overview's picture does. Turn `pvs` off with it: an eye
  // outside the level stands in no leaf that sees the rooms.
  bool from_above = false;
  // Whether anything after the world reads its motion target (a temporal resolve, an upscale, made
  // frames): off, the world's passes leave it unwritten (cleared and dropped in a tiled GPU's
  // own memory: no trip through the frame's), and the classic mode leaves its mask unwritten too
  // (only the modern sky's fix reads it).
  bool motion_read = true;
};

inline constexpr uint32_t kCubeSize = 256;    // a cube face's texels a side
inline constexpr uint32_t kOrthoSize = 2048;  // the sun's and the zenith's maps
inline constexpr int kMaxShadowed = kMaxShadowedLights;
// The widest picture a window draws, width over height (a 32:9 screen's): the cone round the look
// that holds it decides which shadowed lights reach the view (bsp_draw.cpp).
inline constexpr double kWidestAspect = 32.0 / 9.0;
// The share of the light bounced round the room a figure dims by the share of the lights he hides
// at a point, under Options::fill_shadows alone (bsp.wgsl's `indirect`).
inline constexpr double kIndirectShadow = 0.8;
inline constexpr uint32_t kOrthos = 2;  // the sun's and the zenith's
// The orthographic maps hold depth and a stencil: a map's level is closed but where its sky faces
// open it, so a texel no sky face stands over is covered whatever lies under it (the seams, the
// walls' thickness and the cracks between a closed level's faces show nothing above them, and
// would read as open sky to the sun and the sky's light). encode_bsp_shadows.
inline constexpr wgpu::TextureFormat kOrthoFormat = wgpu::TextureFormat::Depth24PlusStencil8;
// THE MOVING CASTERS' CUBES (v2 lit in real time; `set_shadow_casters`): the models a frame hands
// over (players, monsters, the first-person player who is not drawn), drawn each frame into a cube
// of their own for each of the kCasterLights shadowed lights that light them most (the light each
// puts on the middle of their box), and read beside the world's kept cube, the nearer of the two
// the shadow: the shadows that show. The cubes are one atlas, a light's six faces a row, drawn in
// one pass; under it a row more, its first tile the casters seen along the sun (kSunCasterHalfM
// round the eye). A frame's casters are kMaxCasterVerts vertices at most.
inline constexpr uint32_t kCasterSize = 384;  // a caster cube's face, texels a side
inline constexpr uint32_t kMaxCasterVerts = 3 * 24576;
inline constexpr double kSunCasterHalfM = 8;  // the sun's tile of them: half its width, m
// THE CAPSULES (wgsl/capsules.wgsl): the kShadowCapsules casters nearest the eye as vertical
// capsules (their boxes'), shadowing every light that has no caster cube of its own. Which lights
// get the cubes and which casters the capsules: casters.hpp.
// A light's source when the map says nothing of its size, m: a bulb's glow (its shadows sharp).
inline constexpr double kPointSourceM = 0.04;
// A light the player cannot see over the lightmaps (a fill light the map hangs in the air, no
// fitting drawn): it stands for light spread from the room round it, so its figures' shadows are
// soft, as from a wide source of this radius, m, never a bulb's sharp wedge.
inline constexpr double kUnseenSourceM = 0.5;
// A light handed to the sky or to a glowing pool (Options::light_sources): the opening or the pool
// is wide, so its figures' shadows are soft over this radius, m; a lamp face's stay a bulb's.
inline constexpr double kSkySourceM = 1.0;
inline constexpr double kPoolSourceM = 0.6;
// A flame's source radius as a share of its height (a flame is tall and thin): a wall torch's
// 0.14 m, a large flame's 0.26 m, a bonfire's 0.5 m.
inline constexpr double kFlameWidthShare = 0.25;
// A DYNAMIC LIGHT: one a game lights for a moment (a muzzle's flash, a rocket's glow, an
// explosion, a glowing pickup), set each frame (`set_dynamic_lights`). The classic path adds it
// to the lightmaps' light as the classic did, falling off in a straight line to nothing at its
// radius; v2 lit in real time draws it as one more point light.
struct DynamicLight {
  double pos[3] = {0, 0, 0};     // engine metres
  double radius = 5;             // m: where its light ends
  double colour[3] = {1, 1, 1};  // its light at its middle, the lightmaps' units (1: as baked 'm')
  // Its share against the frame's dynamic_strength: a light brighter than the rest of the effects'
  // (a lightning bolt beside a muzzle's flash) stays that much brighter whatever the player sets.
  double boost = 1;
  // Under the lightmaps alone: its light is a share of what the face holds already (colour 1:
  // as much again), not light of its own, so a dark wall stays dark under it. How a 46 map's
  // game lights a wall.
  bool of_wall = false;
  // How wide the glow it comes off is, m (0: a spark's): under the living light what stands closer
  // than this is lit little more than what stands this far off, so a glowing thing lying by a wall
  // does not burn it out.
  double wide_m = 0;
  // The entity it rides on (0: none): that entity's own model is not lit by it, so a glow that
  // comes off part of a model (a grenade's painted ends) lights the room, not the rest of it.
  int entity = 0;
  // The game's own kind of light (0: none given), for the settings that put one kind out.
  uint8_t group = 0;
  // It casts the walls' shadows (Options::moving_casters of the brightest such lights a frame):
  // its cube drawn afresh every frame it shines, as it moves (a lightning bolt's hit).
  bool casts = false;
  // A bright detail's glow on a wall (add_accents): no thing carries it, so no figure beside it
  // is taken for its lamp (mark_lamps).
  bool accent = false;
  // AN AIMED LAMP (a flashlight): it points along the unit `dir`, whole inside cone_cos[0]'s cosine
  // and nothing past cone_cos[1]'s. It is a lamp and no effect: `boost` alone sets its strength,
  // whatever the player has the effects' lights at.
  bool aimed = false;
  double dir[3] = {0, 0, 1};
  double cone_cos[2] = {1, 1};
  double strength(double effects) const { return (aimed ? 1 : effects) * boost; }
  // The share of it that goes the way of `at`: 1 for a light that shines all round.
  double beam_share(const double at[3]) const {
    if (!aimed) return 1;
    const double to[3] = {at[0] - pos[0], at[1] - pos[1], at[2] - pos[2]};
    const double far = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    if (far < 1e-6) return 1;
    const double c = (to[0] * dir[0] + to[1] * dir[1] + to[2] * dir[2]) / far;
    const double in =
        std::clamp((c - cone_cos[1]) / std::max(cone_cos[0] - cone_cos[1], 1e-6), 0.0, 1.0);
    return in * in * (3 - 2 * in);
  }
};

// A LIGHT THAT TAKES LIGHT AWAY for a moment (a spirit's gloom, a tracker's shot), set each frame
// (`set_dark_lights`) and read by the modern look alone: the classic picture takes such lights by
// its own rules. Every solid face in its reach shows that much less, its glow too, through walls as
// the games' own do. With none in reach of the eye a pixel pays one comparison.
enum class DarkFall : uint8_t {
  straight,  // whole at its middle, in a straight line to nothing at its reach
  pool,      // the 46 maps' blob, looked down on: whole to a quarter of its reach across, gone at
             // half of it; whole to half its reach up and down, gone at it
};
struct DarkLight {
  double pos[3] = {0, 0, 0};  // engine metres
  double radius = 5;          // m: where it ends
  double takes[3] = {1, 1,
                     1};  // of what is shown at its middle: 1 all of it; over 1 a black middle
  DarkFall fall = DarkFall::straight;
};
// A frame draws at most this many, the nearest the eye.
inline constexpr int kDarkLights = 4;
// Those of `lights` a frame seen from `eye` draws: the nearest first, none that takes nothing or
// ends farther off than it could be seen.
std::vector<DarkLight> nearest_dark(std::span<const DarkLight> lights, const double eye[3]);

struct GpuJob {
  float o[4], x[4], y[4], z[4], info[4];
};

// A brush model as the shaders move it: its run of vertices (first, end), 1 hidden, its texture
// frame + 1 (0: on the clock) with kMoverAlternate set for its alternate cycles, its offset and its
// turn (a quaternion, x y z w, about the map's origin, before the offset); [0] the world's, its
// offset's w the textures' frames a second (0: kFrameRate).
inline constexpr uint32_t kMoverAlternate = 1u << 31;
struct GpuMover {
  uint32_t range[4];
  float offset[4];
  float rotation[4] = {0, 0, 0, 1};
};

// The moving bodies r_raytrace's rays meet a frame at most (GpuBsp::ray_bodies).
inline constexpr int kRayBodies = 16;
// The points r_raytrace 3's moving lights bounce off a frame at most (GpuBsp::bounce).
inline constexpr int kBouncePoints = 32;
// The pools a frame's lights may shine through (render/wgsl/through_water.wgsl's kPoolsMost).
inline constexpr int kShadowPools = 8;

struct GpuBsp {
  float info[4];
  float info2[4];
  float sky[4];
  float info3[4];  // the floor (minlight), the bounce, the sky's light, filtered (1) or crisp
  float info4[4];  // the bump's depth, m; the pack's sky under v2 (1); the parallax's reach, m;
                   // the relief's highlights' strength
  float veil[4];   // the sky faces' pixels times these (the sky's light, seen and tinted)
  float glow[4];   // the glowing texels' share (x); r_raytrace's level (y), rays (z), bodies (w)
  GpuJob ortho[kOrthos];
  // A lightmap layer's height in the atlas's uv, the layers, the relief on (1), the parallax's
  // depth, m.
  float info5[4];
  float grid[4];  // the light grid's corner, world m; its cell, m (0: no grid this frame)
  float styles[kLightStyles];  // each light style's level now (draw_data.hpp)
  // The moving casters as capsules for the lights without their cube: how many (x), their cubes'
  // edges hard (y 1: Options::soft_casters off), a second view's shadows (z:
  // Options::view_shadows), the bounce's share a figure dims (w: Options::fill_shadows), then
  // each capsule's two ends (xyz, the radius in the first's w), the
  // nearest the eye.
  float capsule_info[4];
  float capsules[kShadowCapsules * 2][4];
  // The moving casters under the sun: an orthographic map of them alone round the eye, a tile of
  // their atlas (info.z 1 when drawn this frame).
  GpuJob sun_caster;
  // The map's sky box (Scene::sky_box): on (1), half a texel of a face (its inset), bits (1 its
  // faces in the palette read, 2 the sky behind all else: Options::sky_behind), the reflections'
  // strength.
  float sky_box[4];
  // How opaque each liquid is: water, slime, lava, a teleporter's face (Options::liquid_alpha).
  float liquid_alpha[4];
  // The flat colours (Options::flat_walls and kin): rgb linear, w 1 on; the sky's -1 in the
  // water's mirror and the room probe alone (Options::sky_played).
  float flat_wall[4];
  float flat_floor[4];
  float fast_sky[4];
  // The sky box's turn this frame (sky_box.hpp's `sky_box_turn`): the matrix's rows; the first
  // row's w the GL look's wave clock (Options::wave_clock), the second's its ripple's most in
  // texels (Scene::warp_reach), the third's 1 for the teleporters' faces as their warped pictures
  // (Options::teleport_field off), 2 for their field lit by the room (Options::teleport_lit).
  float sky_turn[3][4];
  // The textures' detail: x the mip they are drawn from at the nearest (Options::picmip), y 1 for
  // 1 the faces as painted (Options::fullbright), 2 under a white lightmap (Options::unlit), zw
  // unused.
  float detail[4];
  // The classic look's light: its scale (Options::classic_light), the light added to every luxel
  // (Options::classic_lift); z the filtered textures' most taps (Options::anisotropy), w 1 for
  // the sky box sharp (Options::crisp_sky).
  float classic[4];
  // The solid faces' textures: x their saturation, y 1 inverted (Options::saturation, invert); z
  // the lightmaps' saturation (Options::lightmap_saturation), w the dynamic lights' edge
  // (Options::dlight_falloff).
  float paint[4];
  // The casters seen from each light with their cube (casters.hpp's caster_cones), kCasterCones a
  // row of the atlas: the soft shadow searches only along a way inside one of them.
  float caster_cones[kCasterLights * kCasterCones][4];
  // The software look (Options::software): x 1 on, y a style letter's share (software_step), z 1
  // the brightest of a luxel's three colours (software_brightest), w unused.
  float soft[4];
  // The GL look: x the texels' gamma (Options::gl_gamma), y the luxels' gain (gl_light_gain), z
  // their cap (gl_light_cap, 0 none), w flags: 1 no texel lights itself (gl_glow off), 2 the mip
  // nearest (gl_mip_nearest), 4 the 3D card's own mips (`boxed`), 8 its grid (`warp_grid`), 16 its
  // stretched textures (`box_stretched`).
  float gl[4];
  // The liquids' faces: x 1 each at its own opacity where its map marks one (Options::face_alpha),
  // y the GL look's texture prescale an unlit warped or see-through face takes back (gl_intensity),
  // z 1 the see-through faces blended in the display's values (the classic mode).
  float faces[4];
  // r_raytrace's moving bodies (world_rays.hpp's caster_bodies, kRayBodies at most, the order
  // the casters come in): each capsule's two ends, the radius in the first's w; how many in glow.w.
  // Kept in the uniform block: the container's software GPU mis-reads a second storage buffer
  // walked in the same rays as the map's tree (lavapipe, 2026-12).
  float ray_bodies[kRayBodies * 2][4];
  // r_raytrace 3's bounce points (world_rays.hpp's bounce_points): three rows each, the point and
  // its share of the light (w), the face's normal, the light it took; how many in bounce_info.x.
  float bounce[kBouncePoints * 3][4];
  float bounce_info[4];
  // The water the lights shine through (Options::pools): how many (x), then each pool's plan (x0,
  // z0, x1, z1) and its level, extinction and ripples' slope (render/wgsl/through_water.wgsl); y
  // the first of the moment's lights in the frame's list, the map's own before it; z 1 when one of
  // them lies in a pool's water.
  float pool_info[4];
  float pools[kShadowPools * 2][4];
  // r_raytrace's shadows at half resolution (BspDraw::rays): each slot's history kept (1) or not
  // (three a row, xyz), [0][3] the slots filled, [1][3] 1 when "bsp.rays" ran this frame.
  float rays_keep[2][4];
  // The map's lights that throw a figure's shadow (pool_info's w of them), two rows each: the place
  // and reach; the row in the frame's lights, the casters' cube's row, a caster's nearest to it.
  float figure_lights[kCasterLights * 2][4];
  // The box those shadows lie in (figure_cells.hpp): its corner; its cells a metre each way. In
  // w, a bit a light: those in a pool's water; those that reach one's.
  float figure_corner[4], figure_per_m[4];
  // x 1 when a pass after the world's reads the faces' motion (Options::motion_read); y how many
  // dark lights the frame holds (set_dark_lights), then each one's place and reach; what it takes
  // of the three colours at its middle, and its DarkFall.
  float after[4];
  float dark[kDarkLights * 2][4];
};

// THE LIGHT ON A FACE AS THE LOOK SHOWS IT, for what is lit beside the faces and must match them (a
// hit's dust, a trail's smoke, a spent case): `e` the light there in the lightmaps' units (a luxel
// of 128 a 1), `albedo` the thing's own colour (linear). `out` times `albedo` times the frame's
// white_luminance() is what bsp.wgsl's `lit_face` writes for a face of that colour in that light:
// the options' brightness, and under `painted_light` the light multiplied in the display's values.
void face_light(const Options& o, const float albedo[3], const float e[3], float out[3]);

struct BspDraw;
// One of the world's pipelines: its label, the shader's entries it is compiled from, the look it
// draws and whether it is the look's see-through pass. `world_entries` lists them all (the
// modern look's see-through pass serves the lit frames too), `world_shader` is the text they
// are entries of (bsp.wgsl with its includes and its `#budget` lines: shader/features.hpp's `cut`
// gives the text a module is made from); tests/bsp_bsp_shader_test.cpp walks it.
struct WorldEntry {
  const char* label;
  const char* vertex;
  const char* fragment;
  WorldLook look;
  bool over;
};
std::span<const WorldEntry> world_entries();
std::string_view world_shader();
// THE SETS A LOAD MAKES, as bits: the modern look's (the lit frame's, the whole one's and their
// see-through pass), the GL look's (its pass and its see-through pass), the software look's
// (those two and its face numbers' two).
// `kLooksRays`: the modern look's again with r_raytrace's code in it, the set a traced frame is
// drawn through; every other frame's shaders hold none of it (a tree walk's stack slows each pixel
// of a shader that holds it, walked or not: docs/perf.md).
inline constexpr uint32_t kLooksModern = 1, kLooksGl = 2, kLooksSoft = 4, kLooksRays = 8;
inline constexpr uint32_t kLooksAll = kLooksModern | kLooksGl | kLooksSoft | kLooksRays;
// The modern look's solid faces under the living light (bsp_living.hpp), beside `kLooksModern`:
// asked for by name.
inline constexpr uint32_t kLooksLiving = 16;
// The set a look's pipelines belong to.
uint32_t looks_of(WorldLook look);
// The set a frame with these options is drawn through: what a load asks for, and what a game
// checks before a frame in another look (`world_looks_made`).
uint32_t looks_for(const Options& options, const Scene& scene);
// Whether the software look can be drawn from `scene`: it holds the look's palette indices and
// its colourmap (draw_data.hpp). Only then are the look's pipelines made and a frame staged for it.
bool soft_scene(const Scene& scene);
// The set of pipelines the frame staged in `d` draws through (prepare_bsp's uniforms: the mode,
// how it is lit, the software look), so the pick and the shader never disagree.
WorldLook world_look(const BspDraw& d);
// The set the staged frame is drawn through (`looks_of` its look; `kLooksRays` when it is traced),
// the pipeline of its faces, and the one of the faces its rebake never reached, lit in real time
// over the same depth (kNone when it has none). The modern look's are tested equal: the pass draws
// the faces' depth first.
uint32_t looks_staged(const BspDraw& d);
uint32_t world_draw(const BspDraw& d);
uint32_t world_live(const BspDraw& d);
// Whether the staged frame's solid faces are drawn by what light can reach them (bsp_cull.hpp's
// FaceClass, `p_solid` a class): the modern look, culled on the GPU, no rays (their bounce lands
// on every face).
bool world_classed(const BspDraw& d);
// The pipeline the staged frame's solid faces of class `c` are drawn by; kNone when they are drawn
// with every other kind (`world_draw`: another look, r_raytrace). The moment's draws any of them.
uint32_t world_solid(const BspDraw& d, FaceClass c);
// Whether a frame's block has no fog in it (Options::clear_air).
bool air_is_clear(const render::FrameUniforms& frame);

// THE SOFTWARE LOOK'S MIP A FACE (Options::software_view): each face clipped to the view's sides
// and its near plane, its nearest point's depth giving how many pixels a texel spans there (the
// view's scale over the depth, times the texture's stretch in the renderers' four steps, by the
// mean length of its axes as the map stores them (`Surface::axes`): 1 for a texel a unit or more,
// 2 from 0.49, 3 from 0.32, else 4), and the level from that: 0 from a
// pixel up, 1 from 0.4, 2 from 0.2, else 3; written into `d.soft_mip_words` for every vertex of
// the face. A face's level holds across it, as the renderers' surface caches did. A world face
// outside `seen` (the cull's potentially visible set a map surface; empty: every face) or wholly
// outside the view is never drawn and keeps level 0 unclipped. Returns the run of words that
// changed, [first, end) (first >= end: none), the only part sent to the GPU.
struct BspDraw;
// The face numbers' target: whole numbers held exactly in a float.
inline constexpr wgpu::TextureFormat kFaceIdFormat = wgpu::TextureFormat::R32Float;
// The figures' own pass (BspDraw::figure_at): each pixel's view depth and packed normal, and the
// light the figures hide there.
inline constexpr wgpu::TextureFormat kFigureAtFormat = wgpu::TextureFormat::RG32Float;
inline constexpr wgpu::TextureFormat kFigureHiddenFormat = wgpu::TextureFormat::R32Float;
// The same light at a pixel of each four, beside the packed normal there.
inline constexpr wgpu::TextureFormat kFigureHalfFormat = wgpu::TextureFormat::RG32Float;
// "bsp.rays" (BspDraw::rays): a texel for each 2 x 2 of the screen, two floats of three shares, the
// view depth, 1 for a face (bsp.wgsl's rays_pack).
inline constexpr wgpu::TextureFormat kRaysFormat = wgpu::TextureFormat::RGBA32Float;
// The traced moving lights whose shadows the half-resolution pass holds (bsp.wgsl's kRaySlots).
inline constexpr int kRaySlots = 6;
// Each pixel's face number and where its face's run on the row starts (bsp_runs.wgsl).
inline constexpr wgpu::TextureFormat kFaceRunFormat = wgpu::TextureFormat::RG32Float;
std::array<uint32_t, 2> soft_face_mips(BspDraw& d, const render::FrameView& view, const Options& o,
                                       std::span<const uint8_t> seen);

// The cubes a frame may draw for lights new to a slot: every slot when no cube is drawn yet (the
// map's first frame that shadows anything, the load's) and `first_all` is on, else
// `fresh_cubes`. A map's first frames under a look that casts no shadow (the classic) leave its
// first shadowed frame the load's still, so it never shows lights unshadowed for frames.
inline size_t fresh_cube_budget(const Options& o, bool any_cube_held, int cube_slots) {
  return !any_cube_held && o.first_all ? size_t(std::max(cube_slots, 0))
                                       : size_t(std::max(o.fresh_cubes, 0));
}

struct BspLiving;
struct BspDraw {
  const Scene* scene = nullptr;
  wgpu::Buffer vertices, indices;
  // Index ranges by kind (draw_data.hpp's `Kind`): first, count.
  uint32_t range[kKinds][2] = {};
  wgpu::Texture atlas, light;
  // r_virtual_textures (atlas_pages.hpp): asked before create_bsp; `pages` the streamed atlas when
  // made (then `atlas` is a stand-in of the same mips that nothing reads), `page_mips` its levels
  // below the file's.
  bool pages_wanted = false;
  std::shared_ptr<render::VirtualTexture> pages;
  std::shared_ptr<const std::vector<std::vector<uint8_t>>> page_mips;
  gpu::FrameGate page_gate;    // the frames the stream's feedback is still on the GPU for
  wgpu::Texture surface;       // the textures' relief (Scene::surface), or a 1 x 1 flat stand-in
  wgpu::Texture cover;         // how solid each texel is (Scene::cover), or a 1 x 1 solid stand-in
  bool warp_grid = false;      // the liquids' and the sky's faces are cut on the GL look's grid
  float warp_reach = 8;        // that ripple's most, texels
  bool boxed = false;          // the atlas holds the 3D-card renderers' mips too (Scene::box_row)
  bool box_stretched = false;  // and those textures' sides are powers of two
  wgpu::Texture sky_box;       // the map's sky box (Scene::sky_box), or a 1 x 1 stand-in unread
  // The software look's palette indices (Scene::palette_indices) and colourmap (Scene::colormap),
  // or 1 x 1 stand-ins unread (Options::software off for the scene).
  wgpu::Texture palette_indices, colormap;
  // The software look's mip a face (Options::software_view): each face's run of vertices (first,
  // end) and a word a vertex (`soft_mips`, read by the vertex stage): this frame's level in the
  // low two bits, the face's number (from 1) above.
  std::vector<std::array<uint32_t, 3>> soft_faces;  // first, end, the map's surface
  // A face's brush model (its row in mover_rows; 0 the world's, which never moves), the sphere
  // round its vertices at the map's place (centre, radius): a frame skips a face whose sphere lies
  // wholly outside a side of the view without clipping it, and the step its texture's axes make
  // (1 to 4, from Surface::axes; kept beside the sphere so a frame reads no surface) (made beside
  // mover_rows).
  std::vector<uint8_t> soft_level;  // each face's level in soft_mip_words now
  std::vector<uint32_t> soft_model;
  std::vector<std::array<double, 4>> soft_bounds;
  std::vector<uint8_t> soft_step;
  std::vector<uint32_t> soft_mip_words;
  wgpu::Buffer soft_mips;
  // The software look's face numbers (kFaceIdFormat): the number of the face nearest at each
  // pixel, drawn by "bsp.ids" (`p_ids` through `ids_group`, which binds the 1 x 1 blank in its
  // place) before the faces, so a face's fragment can find where its run on the row starts and
  // ends (bsp.wgsl's `soft_span`).
  wgpu::Texture face_ids, face_ids_blank;
  wgpu::TextureView face_ids_view;
  // The passes draw the numbers into `face_raw`; "bsp.ids.runs" (`p_runs`, bsp_runs.wgsl) then
  // writes `face_ids` (kFaceRunFormat) from them, each number beside its run's first pixel, so a
  // fragment finds its run's start in one read. No `runs_group` without the software look.
  wgpu::Texture face_raw;
  wgpu::TextureView face_raw_view;
  wgpu::BindGroupLayout runs_layout;
  wgpu::BindGroup runs_group;
  uint32_t p_runs = 0;
  wgpu::BindGroup ids_group;
  uint32_t p_ids = 0;
  // The same for the see-through faces before their pass ("bsp.ids.over": no depth test).
  uint32_t p_ids_over = 0;
  // The software look's faces drawn over the face numbers' depth, tested equal and kept, so each
  // pixel is shaded once (bsp_draw.cpp takes it when no fragment of the pass can be left out).
  uint32_t p_soft_equal = 0;
  // THE FIGURES' SHADOWS IN THEIR OWN PASS (the modern look with Options::lightmap_shadows): the
  // faces' depth and each pixel's point first ("bsp.figures.at", `p_figure_at` through
  // `ids_group`, into `figure_at`), the light the figures hide at a pixel of each four
  // ("bsp.figures.half", `p_figures_half` through `figure_half_group`, into `figure_half`) and at
  // each ("bsp.figures", `p_figures` through `figure_group`, into `figure_hidden`: from the
  // quarter's where they agree, worked out along the shadows' edges), then the faces over that
  // depth, tested equal (`world_draw`), reading it: each pixel's shadow worked out once, and the
  // faces' shader lighter by the whole of it (bsp.wgsl's `fs_modern`). kNone without the
  // set.
  wgpu::Texture figure_at, figure_half, figure_hidden;
  wgpu::TextureView figure_at_view, figure_half_view, figure_hidden_view;
  wgpu::BindGroup figure_half_group, figure_group;
  uint32_t p_figure_at = gpu::PipelineSet::kNone, p_figures = gpu::PipelineSet::kNone;
  // The same with no path through a pool's surface in it.
  uint32_t p_figures_dry = gpu::PipelineSet::kNone;
  uint32_t p_figures_half = gpu::PipelineSet::kNone, p_figures_half_dry = gpu::PipelineSet::kNone;
  // The modern faces' depth alone, drawn before them where no pass of their own drew it (a frame
  // with no figures' shadows, a second view: bsp_views.cpp).
  uint32_t p_depth = gpu::PipelineSet::kNone;
  // R_RAYTRACE'S SHADOWS AT HALF RESOLUTION (bsp.wgsl's fs_rays, rays_read): with r_raytrace on
  // and a moving light to trace, the figures' own pass runs (its points in `figure_at`), then
  // "bsp.rays" (`p_rays` through `rays_group`) traces the first kRaySlots such lights' shadows
  // once for each 2 x 2 of the screen into `rays_out`, blended with `rays_history` (last frame's,
  // copied after the pass), and the faces read it (the world's group, binding 25). `rays_at` are
  // the slots' lights' places this frame, `rays_were` how many, `rays_ran` whether the pass ran:
  // a slot keeps its history only when it holds the same light where it stood (prepare_bsp).
  wgpu::Texture rays_out, rays_history;
  wgpu::TextureView rays_out_view, rays_history_view;
  wgpu::BindGroup rays_group;
  uint32_t p_rays = gpu::PipelineSet::kNone;
  std::array<std::array<float, 3>, kRaySlots> rays_at{};
  int rays_were = 0;
  bool rays_ran = false;
  bool rays_now = false;  // "bsp.rays" runs this frame (prepare_bsp)
  // The software look's see-through faces in the layers they are blended in, the farthest first
  // (bsp_draw.cpp's over_layers, each frame): runs of `indices` (first, count).
  std::vector<std::vector<std::array<uint32_t, 2>>> over_layers;
  // The pixels each of them covers (x0, y0, x1, y1, the last two outside): all its passes touch.
  std::vector<std::array<int32_t, 4>> over_boxes;
  // The boxes "bsp.ids.runs" works in, kRunsBox bytes apart: the whole screen, then a layer each.
  wgpu::Buffer runs_boxes;
  // Each map surface's run of the drawn `indices` (first, count; 0 0 a surface not drawn).
  std::vector<std::array<uint32_t, 2>> face_draws;
  // A map surface: 1 when its picture has holes (Scene::cover: a grate). Empty: none has.
  std::vector<uint8_t> face_holes;
  // THE WINDOWS DRAWN AS REAL GLASS (bsp_glass.hpp): while `panes_taken`, the see-through faces
  // (kGlass, kGlassThin) are these runs of `indices` alone, the ones no pane of glass replaces.
  bool panes_taken = false;
  std::vector<std::array<uint32_t, 2>> panes_left;
  // The scene's rebaked light (RGB9E5) and its direction (RGBA8), or 1 x 1 stand-ins.
  wgpu::Texture rebake_rgb, rebake_dir, rebake_bounce;
  wgpu::Buffer uniform, lights, jobs;
  // The light grid: each cell's first entry (kGridCells + 1: the last the lists' end), then the
  // lists, light indices (prepare_bsp); `grid_refs` this frame's entries.
  wgpu::Buffer grid;
  std::vector<uint32_t> grid_rows;
  uint32_t grid_refs = 0;
  // The cells the figures' shadows can fall in (figure_cells.hpp), after the lists' room in `grid`;
  // `figures_dry`: no pool's water within reach of a light that throws them (`p_figures_dry`).
  std::vector<uint32_t> figure_words;
  std::vector<CasterWay> figure_ways;   // this frame's casters, a light's after another's
  std::vector<CasterBox> figure_boxes;  // those the last light sees
  bool figures_dry = false;
  wgpu::Texture cubes, orthos;
  std::vector<wgpu::TextureView> cube_layers;  // a view a cube, its six sides in it
  // The moving casters (set_shadow_casters): their triangles, world m, and this frame's cubes.
  std::vector<float> casters;
  std::vector<CasterBox> caster_boxes;
  uint32_t caster_count = 0;  // vertices uploaded this frame
  wgpu::Buffer caster_vertices;
  wgpu::Texture caster_cubes;  // the atlas: a light a row, a face a column
  wgpu::TextureView caster_target, caster_cubes_view;
  int caster_lights = 0;  // this frame's lights with a caster cube (prepare_bsp)
  // Each caster cube face's draws (prepare_bsp): its runs of the casters' vertices as first and
  // count in `caster_runs`, from caster_face_first[light * 6 + face] to the next one's.
  std::vector<uint32_t> caster_runs;
  uint32_t caster_face_first[kCasterLights * 6 + 1] = {};
  bool sun_caster = false;  // this frame's casters drawn along the sun (prepare_bsp)
  uint32_t p_caster = 0;
  wgpu::TextureView ortho_layers[kOrthos];
  wgpu::TextureView cubes_view, orthos_view;
  wgpu::Sampler light_sampler, compare;
  // The map's faces as a tree of boxes and this frame's figures as capsules, which the rays of
  // r_raytrace walk (group 1 of the world's pass; set_bsp_trace, before create_bsp).
  render::TraceScene trace;
  std::shared_ptr<BspLiving> living;  // the living light's half (add_living_look)
  bake::Bvh ray_world;                // the same tree on the CPU, for r_raytrace 3's bounce rays
  // Each of its triangles' texture (world_rays.hpp's world_textures), and their colours in linear
  // light (draw_data.hpp's texture_means), filled on the first frame that bounces.
  std::vector<uint32_t> ray_textures;
  std::vector<std::array<float, 3>> ray_albedo;
  wgpu::BindGroupLayout layout, fix_layout, shadow_layout;
  // The device lists fewer than kWideTextures textures a stage (a browser's: 16). The modern look's
  // faces are then all drawn by the plain one's shader, which the living light then lights: no
  // figures' pass, no light of the moment over a lightmap, no r_raytrace, no streamed atlas. A load
  // there makes the modern look or the classic ones, the ones it asked for first.
  bool narrow = false;
  uint32_t layout_reads = ~0u;  // the bindings `layout` holds, a bit each
  wgpu::BindGroup group, fix_group, shadow_group;
  // The room round the eye the shiny faces fall back to (render/room_probe.hpp; set_bsp_probe),
  // else a 1-texel blank cube, which they read as none.
  wgpu::Texture probe_blank;
  wgpu::TextureView probe_blank_view, probe_view;
  wgpu::Texture mask;
  wgpu::TextureView mask_view;
  // The classic look's see-through faces blend in the display's values: the frame behind them,
  // copied before their pass (`p_copy` through `copy_group`), read in place of `rebake_bounce`
  // (which the classic look never reads) through `scene_group`.
  wgpu::Texture scene_copy;
  wgpu::TextureView scene_copy_view;
  wgpu::BindGroup scene_group, copy_group;
  // The view through a teleporter (Options::teleport_view): its picture, read in place of
  // `rebake_bounce` by the teleporters' faces alone, through `tele_group`.
  wgpu::TextureView tele_window;
  wgpu::BindGroup tele_group;
  // The pads' columns (Scene::column_vertices), their own buffers, drawn with the window alone.
  wgpu::Buffer column_vertices, column_indices;
  uint32_t column_count = 0;
  // The world's pass and its see-through pass, a pipeline a look (by `WorldLook`); kNone for a
  // look whose set this load did not make. `looks_made`: the sets made, as bits.
  // `p_traced`: the modern looks' with r_raytrace's code; `p_live`: the solid faces the rebake
  // never reached (`live_faces`: the scene has some).
  std::array<uint32_t, kWorldLooks> p_draw{}, p_liquid{}, p_traced{};
  uint32_t p_live = gpu::PipelineSet::kNone, p_live_traced = gpu::PipelineSet::kNone;
  // The modern look's solid faces (bsp.wgsl's `solid`), a pipeline a FaceClass: without the
  // moment's lights and the sky in real time, without the lights, whole; `[1]` the same for a frame
  // with no fog in it. `p_others`: every other kind, by the first's code whole (kNone in a look
  // without them).
  std::array<std::array<uint32_t, kFaceClasses>, 2> p_solid{};
  uint32_t p_others = gpu::PipelineSet::kNone;
  bool live_faces = false;
  uint32_t looks_made = 0;
  mutable uint32_t looks_missed = 0;  // the sets a frame asked for in vain, each said once
  uint32_t p_fix = 0, p_veil = 0, p_copy = 0, p_shadow = 0;
  // bsp_sky_wall.hpp's: where a sky face is the nearest thing, and its depth put back.
  uint32_t p_sky_mask = gpu::PipelineSet::kNone, p_sky_wall = gpu::PipelineSet::kNone;
  uint32_t p_ortho = 0, p_ortho_sky = 0, p_ortho_shut = 0;  // an orthographic map's three steps
  // This frame's (prepare_bsp).
  GpuBsp staged{};
  bool sky_rect_found = false;  // `staged.sky` looked up for this scene
  std::vector<GpuLight> frame_lights;
  std::vector<uint8_t> frame_steady;    // by frame light: 1 the map's, 0 the moment's
  std::vector<float> frame_fade;        // by frame light: its share shown (its cube's fade)
  std::vector<CasterHold> caster_held;  // the lights throwing the figures' shadows, faded
  std::vector<GpuJob> frame_jobs;       // every slot's six cube faces, then the orthographic maps
  int shadowed = 0;
  // THE SHADOW MAPS KEPT: the world they see does not move, so a light's cube is drawn when the
  // light takes a slot (or moves) and kept while it holds it, and an orthographic map when its
  // camera changes. A slot's key is its light's place and reach as the GPU sees them.
  CubeSlots slots;  // light_pick.hpp: each slot's light, when it was last read
  // The cubes this device holds, a layer each: kMaxShadowed, or its texture array's most.
  int cube_slots = kMaxShadowed;
  int shadows_waiting = 0;       // this frame's casters over the budget, unshadowed (prepare_bsp)
  std::vector<int> fresh_slots;  // this frame's slots to draw (prepare_bsp)
  // What each of them draws (cube_faces.hpp): the map's faces that cast, and for each fresh slot
  // its six sides' runs of them in `cube_draws`.
  ShadowFaces shadow_faces;
  std::vector<uint32_t> cube_draws;
  std::vector<std::array<uint32_t, 7>> cube_first;
  // This frame's lights chosen (light_pick.hpp), kept to reuse their room; `reach` the clusters
  // each of the map's lights touches (made once).
  std::vector<LightOffer> offers;
  LightChoice choice;
  std::vector<std::array<float, 4>> caster_keys;
  std::vector<uint8_t> caster_moving;  // by caster: 1 a moving light (a fresh cube a frame)
  CubeDeal deal;
  std::vector<int> caster_row;        // by drawn light: its row in the deal (-1 none)
  std::vector<size_t> frame_casters;  // the lights with their cube, as frame_lights' indices
  double last_time_s = 0;             // the last prepare_bsp's view time (the fades' clock)
  LightReach reach;
  std::array<GpuJob, kOrthos> ortho_drawn{};  // what each orthographic map holds
  std::array<bool, kOrthos> ortho_held{};
  std::array<bool, kOrthos> ortho_fresh{};  // this frame's to draw
  Options options;
  // The light styles' patterns (draw_data.hpp), empty the light as baked (set_light_style).
  std::array<std::string, kLightStyles> light_styles;
  wgpu::Buffer frames;  // the animated textures' frames (Scene::frames)
  // The brush models' runs of vertices and where each stands now (set_movers), [0] the world's.
  wgpu::Buffer movers;
  std::vector<GpuMover> mover_rows;
  bool movers_dirty = false;
  BspCull cull;
  std::vector<DynamicLight> dynamic;  // this frame's (set_dynamic_lights)
  std::vector<DarkLight> dark;        // this frame's (set_dark_lights)
  std::vector<uint8_t> areas;  // the areas shown, one bit each (set_areas); empty: every area
  std::vector<PointLight> dynamic_points;  // the same as v2's point lights
  std::vector<float> lamp_points;          // their places, xyz a light (mark_lamps)
  // Over the lightmaps: each dynamic light's cube (its first layer, -1 none) and the cube's far,
  // m, so the lightmaps' own path shadows it (bsp.wgsl's dynamic_light).
  std::vector<std::array<float, 2>> dynamic_cubes;
  // This frame's: whether a sky face can be on screen (`kinds_may_show`). When not, the passes that
  // fill the sky's pixels have none: "bsp.sky" and "bsp.veil" are empty, and the caller may leave
  // out its own (the far land, the sky, the clouds).
  bool sky_shown = true;
  // Whether a see-through face drawn here can be: when not, there is no "bsp.liquids" pass.
  bool over_shown = true;
  // The scene's lava lights and teleporters' lights (made once).
  std::vector<PointLight> lava, slime, portals;
  std::vector<PointLight> lava_points, slime_points;  // this frame's, at the options' strengths
  // Each lava light's level now: how brightly the lake under it glows against its mean
  // (bsp_liquids.hpp's level_lava_lamps, off the lake the last frame drew); empty: 1.
  std::vector<float> lava_levels;
  std::vector<int32_t> lava_bodies;  // and the liquid slot each stands over (-1: none)
  // How the map's fires lean in the air of what goes by (bend_fires), a frame behind: the shadows
  // they throw lean with them. Empty: they stand.
  std::vector<render::FlameBend> fire_bends;
};

// `looks`: the sets of the world's pipelines this load makes (the header's A LOAD MAKES THE SETS
// IT IS ASKED FOR); every one by default.
void create_bsp(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& draw, const Scene& scene,
                const wgpu::BindGroupLayout& frame, uint32_t looks = kLooksAll);
// The sets in `looks` this world has not made yet, added to `pipelines` (one already there by
// its label is taken, not made again). A load step: inside `gpu::begin_load` and `gpu::end_load`
// when the load is over, with `pipelines.finish` before the next frame.
void add_world_looks(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& draw,
                     uint32_t looks);
// Whether every set in `looks` is made.
bool world_looks_made(const BspDraw& draw, uint32_t looks);
// Whether the set of the frame staged in `draw` is made; when not, an error line names the look
// once and the passes that draw the world leave it out.
bool world_look_made(const BspDraw& draw);
// The mask at the targets' size (again when they change).
void create_bsp_targets(gpu::Device& device, BspDraw& draw, const render::FrameTargets& targets);
// This frame's lights (picked round the eye, flickered at the view's time) and shadow cameras.
void prepare_bsp(gpu::Device& device, BspDraw& draw, const render::FrameView& view,
                 const Options& options);
// This frame's dynamic lights (before `prepare_bsp`); the classic draws at most kMaxDynamic.
inline constexpr int kMaxDynamic = 32;
// The room's cube the shiny faces march where the screen's picture ends (bsp_views.hpp's
// `probe_cube`: the room's while it is drawn, else nullptr, the blank); the group made again
// when it changes.
void set_bsp_probe(gpu::Device& device, BspDraw& draw, const wgpu::TextureView* cube);
// The picture of the view through a teleporter (bsp_views.hpp's `BspPortal`, the frame's size),
// which its faces show while Options::teleport_view is on; the groups made again when it changes.
void set_tele_window(gpu::Device& device, BspDraw& draw, const wgpu::TextureView& window);
// The map's faces for r_raytrace's rays (world_rays.hpp's `world_trace`); before create_bsp,
// which otherwise makes an empty one. The figures' capsules go in each frame by prepare_bsp, from
// the casters' boxes (GpuBsp::ray_bodies).
void set_bsp_trace(gpu::Device& device, BspDraw& draw, const render::TracePack& pack);
// r_virtual_textures: the texture atlas streamed through a virtual texture (atlas_pages.hpp), from
// the next create_bsp.
void set_bsp_pages(BspDraw& draw, bool on);
// The stream's frame, when the world has one: `begin` before the world's passes, `end` after
// them in the same encoder, `submitted` after the submit (prepare_bsp streams the pages asked).
void begin_bsp_pages(BspDraw& draw, wgpu::CommandEncoder& encoder);
void end_bsp_pages(gpu::Device& device, BspDraw& draw, wgpu::CommandEncoder& encoder);
void bsp_pages_submitted(gpu::Device& device, BspDraw& draw);
void set_dynamic_lights(BspDraw& draw, std::span<const DynamicLight> lights);
// This frame's lights that take light away (before `prepare_bsp`).
void set_dark_lights(BspDraw& draw, std::span<const DarkLight> lights);

// THE BRIGHT DETAILS' GLOWS (Scene::accents, r_light_accents): the `most` whose light reaches
// nearest `eye` appended to `out` as dynamic lights that cast nothing, the nearest first, so the
// frame's own lights keep their room under kMaxDynamic.
inline constexpr size_t kAccentsDrawn = 8;
void add_accents(const Scene& scene, const double eye[3], size_t most,
                 std::vector<DynamicLight>& out);
// The areas this frame shows (a version 38 map's, one bit an area: bsp/map.hpp's
// `potentially_visible`); empty, every area. A leaf in an unshown area draws none of its faces.
void set_areas(BspDraw& draw, std::span<const uint8_t> areas);
// This frame's moving casters (before `prepare_bsp`): their triangles, world m, nine floats a
// triangle (kMaxCasterVerts vertices at most; past them, the rest cast nothing), and each one's box
// (the lights that light one of them most get the cubes).
void set_shadow_casters(BspDraw& draw, std::span<const float> triangles,
                        std::span<const CasterBox> boxes);
// THE MOVING MODELS: a brush model (a door, a plat, a button; model k of the map, k > 0) drawn
// `offset` engine metres from where the map built it, or not drawn at all when `hidden` (an
// entity the game removed). A model not named keeps its last place; all start at the map's.
// `frame` steps its animated textures from each face's own place in its sequence (frame mod the
// sequence's length; an entity's frame, as a family that drives them so asks); -1 turns them on
// the map's clock as the world's. `rotation` (a unit quaternion x, y, z, w in the engine's frame)
// turns it about the map's own origin before the offset: a rotating door, a turning fan.
// `alternate` draws its textures' alternate cycles where they have one (Scene::frames): a button
// pressed or shot shows its spent look until it is ready again.
struct Mover {
  uint32_t model = 0;
  double offset[3] = {0, 0, 0};
  float rotation[4] = {0, 0, 0, 1};
  bool hidden = false;
  int32_t frame = -1;
  bool alternate = false;
};
void set_movers(BspDraw& draw, std::span<const Mover> movers);
// The animated textures' frames a second on the map's clock (kFrameRate unless set; a family
// whose world turns at another rate sets its own).
void set_texture_rate(BspDraw& draw, double frames_per_second);
// Light style `style` (0 .. 63) played from now on as `pattern`: letters 'a' (dark) .. 'z', 'm'
// the light as baked, ten a second (draw_data.hpp's `style_level`); empty for steady.
void set_light_style(BspDraw& draw, int style, std::string_view pattern);
// "bsp.shadows" alone: the cubes and the orthographic maps prepare_bsp found stale (encode_bsp
// draws them first; a window warming a map up offscreen draws only these).
void encode_bsp_shadows(const BspDraw& draw, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// "bsp.shadows", "bsp", "bsp.liquids" and "bsp.sky": the map into the cleared targets.
// `with_over` false leaves "bsp.liquids" out for the caller's `encode_bsp_over` after the models
// and flames: that pass writes no depth, so whatever is drawn after it is drawn over the
// see-through faces in front of it (a torch behind a teleporter's face shown in it). `open` false
// leaves "bsp.sky" out for the caller's `open_sky` after its figures (bsp_sky_wall.hpp).
void encode_bsp(const BspDraw& draw, const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                wgpu::CommandEncoder& encoder, const render::FrameTargets& targets,
                const render::FrameGroup& frame, bool with_over = true, bool open = true);
// "bsp.liquids" alone (`encode_bsp` with `with_over` false drew the rest): the see-through faces
// blended over the frame as it is, the depth tested and kept. Nothing when none is see-through or
// none can be on screen (`over_drawn`).
bool over_drawn(const BspDraw& draw);
void encode_bsp_over(const BspDraw& draw, const gpu::PipelineSet& pipelines,
                     render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                     const render::FrameTargets& targets, const render::FrameGroup& frame);
// "bsp.veil", after the sky and the clouds: the sky faces' pixels times the options' sky light
// and tint (nothing when both are 1, or in the classic mode).
void encode_bsp_veil(const BspDraw& draw, const gpu::PipelineSet& pipelines,
                     render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                     const render::FrameTargets& targets);

// The lights the scene's lava gives off: a grid over each pool's top, each its share of the
// pool's glow (physical, cd), just over the surface. `core_c` the melt's temperature, `cover` the
// share crusted.
std::vector<PointLight> lava_lights(const Scene& scene, double core_c = 1150, double cover = 0.75);
// The lights the scene's slime gives off: the same grid, a faint green of `luminance` cd/m^2.
std::vector<PointLight> slime_lights(const Scene& scene, double luminance = 3);
// The lights the teleporters give off: one 0.8 m before each panel, a cool grey-white, breathing
// slowly, its brightness by the panel's area; `seen` (its panel glows), so it throws a figure's
// shadow.
std::vector<PointLight> portal_lights(const Scene& scene);

}  // namespace ge::bsp::app
