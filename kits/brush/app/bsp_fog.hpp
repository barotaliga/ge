// A CLASSIC MAP'S OWN AREAS OF FOG (render/fog.hpp's `FogVolume`), read off the map when it
// loads, and the BSP renderer's sun map handed to the fog as its casters:
//
// - PLACED BY THE MAP: a `fog_volume` entity, a brush entity (`model "*n"`: its brush model's box)
//   or a point one (`origin` and `size "x y z"`, map units, z up), with the keys `density` (its
//   extinction at its floor, 1/m), `albedo "r g b"`, `glow "r g b"` (its own light, cd/m2 a metre
//   of extinction), `falloff` (1/m), `edge` (m), `phase`, `noise`, `noise_size` (m), `wind "x y z"`
//   (m/s, map axes), `flicker` and `sky` (0..1; unset, measured). A hall's dust, a crypt's mist.
// - ITS FOG BRUSHES (46, `brush_fogs`): each `Map::fogs` box as an even fog of its material's
//   colour, opaque at its depth, lit by that colour (`FogRows::book`, `brush_glow`), in place of
//   the game's own blend toward it.
// - OVER ITS LIQUIDS: a glowing haze over each pool of lava, thickest at the melt and rising on its
//   heat, flickering as it glows, and a faint green one over each pool of slime (`FogRows`).
// - FROM THE AIR (M51c): with the day's air handed in (`FogRows::air`, a `wind::Climate`, and the
//   solar hour), the fog that air lays over each pool of water and slime (wind/mist.hpp's
//   `mist_at` at its surface, the site seeing the pool's share of the sky): steam rising in
//   wisps off a pool far warmer than the air (`Climate::water_c` is the pools'), a radiation fog
//   on a clear, still night over an open one, drawn by render/mist_fog.hpp's `mist_volume`. A
//   windy night mixes the radiation fog away; steam rises in any wind. Without the air, none.
// - THE SKY'S SHARE (`FogVolume::sky`) of each: rays straight up from a grid of 8 x 8 points over
//   its floor, open where the first face they meet is a sky face, so a closed hall's dust takes no
//   light from the sky and a yard's all of it.
// - THE SUN'S CASTERS: the fog's light past the BSP renderer's own sun map (bsp_draw.hpp's first
//   orthographic map, `Options::fog_sun` draws it with the lightmaps' light too), so a hall's dust
//   shows the shafts the sun throws through its windows (`BspFogShadow`).
//
// - ALL ITS AIR (`map_flat_fog`): the map's own flat fog (map_fog.hpp: the worldspawn's `fog`, or
//   the `fog` command's) as the renderer's one colour by distance (render/view.hpp's `FlatFog`).
//
// The volumes are a pure function of the scene; the frame hands them to `render::prepare_fog`.
//
// ge:summary A classic map's own areas of fog: placed fog volumes, the haze over its lava and slime
// ge:keywords bsp brush fog fog-volume fog_volume dust haze lava-haze slime-haze sky-share
// ge:keywords bsp_fog sun-map casters shafts window bsp_fog_shadow steam-fog pool_mist climate
// ge:keywords map_flat_fog flat-fog map-fog skyfog brush_fogs fog-brush fogparms r_fog_areas
// ge:keywords lid_hazes haze-lids mover-lid bridge-over-slime
// ge:skill brush render
// ge:test tests/brush_bsp_fog_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/map_fog.hpp"
#include "brush/material.hpp"
#include "gpu/device.hpp"
#include "render/fog.hpp"
#include "render/shadows.hpp"
#include "wind/climate.hpp"
#include "wind/mist.hpp"

namespace ge::brush::app {

struct FogRows {
  bool placed = true;  // the map's `fog_volume` entities
  // The haze over a pool of lava: its height (m; no more than the room over the pool), its
  // extinction at the melt (1/m) thinning by `falloff` (1/m) upward, its own light (cd/m2 a metre
  // of extinction) and its flicker.
  bool lava = true;
  double lava_height = 1.6, lava_density = 0.12, lava_falloff = 1.5;
  // A faint heat haze, never a glare: looked down into a pit, a haze four times as thick and as
  // bright as this whited the melt out (dm2); at three times this a pool across a room was a flat
  // pale band (e1m6, start).
  double lava_glow[3] = {75, 18, 2.4};
  float lava_flicker = 0.2f;
  // The faint green haze over a pool of slime. Its light is set against the rooms the eye is
  // adapted to at night (about 5 cd/m2): much more hides the pool in neon.
  bool slime = true;
  double slime_height = 1, slime_density = 0.08;
  double slime_glow[3] = {0.4, 1.6, 0.3};
  // The day's air (null: none) and the solar hour it is asked at: the fog it lays over each pool
  // of water and slime. Its wind drifts the fog along the map's +x, by the pool's sky share.
  const wind::Climate* air = nullptr;
  double hour = 21;
  // A 46 map's fog brushes (Map::fogs), each by its material's colour and depth in `book` (null:
  // none): a uniform fog glowing its own colour, as thick at its depth as the game's opaque. The
  // game's fog is a flat colour, never lit, so the room's light takes only `brush_albedo` of it
  // (the rest of its colour would come out redder under warm lamps). Its glow is set, as the
  // liquids' are, against the rooms the eye is adapted to at night: whoever draws it by day
  // multiplies it by `own_light_gain`.
  const MaterialBook* book = nullptr;
  double brush_glow = 5;      // cd/m2 a metre of extinction, at the colour's full white
  double brush_albedo = 0.1;  // the share of the colour it scatters of the light round it
};

// One `fog_volume` entity as a volume (its sky share left at 1); false when it is not one, or has
// no box (neither a brush model nor a size).
bool fog_volume_of(const Map& map, const Entity& entity, render::FogVolume* out);

// The share of the volume's floor open to the sky straight up (1 when nothing is over it).
double sky_share(const Scene& scene, const render::FogVolume& volume);

// The fog the day's air lays over the pool `pool` at `hour`, seen from a site that sees `sky` of
// the sky (`MistKind::none` when the pool is lava or nothing lies).
wind::Mist pool_mist(const LiquidPatch& pool, const wind::Climate& air, double hour, double sky);

// HOW MUCH OF ITS GLOW A FOG BRUSH GIVES, by its depth in map units: the game lays its fog over the
// picture in display values, its share the root of the way through it, which over a dark room is
// light that grows evenly with the way. A volume's own light grows by its extinction, 3 depths'
// worth: right once the eye sees through the whole depth, three times too much near it. A fog
// deeper than a room is long (1700 and 1800 units, a room's 400) stood there as a white wall, so
// its glow is what makes the two alike a room's length away.
inline constexpr double kFogSeenUnits = 400;
double brush_glow_share(double depth_units);

// A FOG ANKLE-DEEP ON A FLOOR is no volume: thinner than the frame's fog cells are deep, it showed
// their rows as dark rings round the eye. The material pass lays it over the faces in it instead,
// worked out exactly at each point (material_scene.hpp's fog pass, `SceneFog::laid`).
inline constexpr float kFogThinUnits = 64;
inline bool thin_fog(const Fog& f) { return f.maxs[2] - f.mins[2] <= kFogThinUnits; }

// A 46 map's fog brushes as volumes, by their materials in `rows.book` (none without it), all but
// the thin ones.
std::vector<render::FogVolume> brush_fogs(const Map& map, const FogRows& rows);

// Every volume of the scene: the placed, then the fog brushes', then the lava's, then the slime's,
// then the air's over the pools (with `rows.air`), each with its sky share (a placed one's `sky`
// key kept).
std::vector<render::FogVolume> bsp_fog(const Scene& scene, const FogRows& rows = {});

// THE DOORS AND BRIDGES OVER A HAZE: `made` (bsp_fog's volumes) as drawn this frame, in
// `drawn`, each covered volume's cover lowered to under every brush model where it stands now
// (`movers`, the frame's place_brushes): a bridge brought out over a slime pit by a button holds
// the haze under it, which rose through it when only the fixed walls were read. A turned model (a
// rotating door, a fan) lids by the box round it as turned; a hidden one lids nothing. `lidded`
// keeps which volumes were lowered, so a volume is copied back from `made` only when a model has
// come or gone over it.
struct HazeLids {
  std::vector<render::FogVolume> drawn;
  std::vector<uint8_t> lidded;
};
void lid_hazes(const Map& map, std::span<const Mover> movers,
               std::span<const render::FogVolume> made, HazeLids& lids);

// THE MAP'S FLAT FOG (map_fog.hpp) as the renderer's (render/view.hpp's `FlatFog`): its density
// over 64 a map unit in metres, its colour from sRGB to linear (a colour above 1 kept), its sky
// share the map's `skyfog` or else `player_sky`, times its alpha; none at a density of 0 or less.
render::FlatFog map_flat_fog(const MapFog& fog, double player_sky);

// The BSP renderer's sun map (its first orthographic map) as the fog's casters.
render::OrthoShadow bsp_sun_map(const BspDraw& draw);

struct BspFogShadow {
  wgpu::Buffer params;
  wgpu::BindGroup group;  // render/shadows.hpp's layout: bind it with render::bind_fog_shadows
};
// The block and the group over `draw`'s maps (after create_bsp).
void create_bsp_fog_shadow(gpu::Device& device, BspFogShadow& shadow, const BspDraw& draw);
// The block for this frame's eye (after prepare_bsp).
void prepare_bsp_fog_shadow(gpu::Device& device, BspFogShadow& shadow, const BspDraw& draw,
                            const render::FrameView& view);

}  // namespace ge::brush::app
