// A CLASSIC MAP'S LIQUIDS AS OURS (the v2 BSP renderer, bsp_draw.hpp): each group of a liquid's
// top surfaces (draw_data.hpp's `LiquidPatch`) made a body of engine/water (a volume from its
// level down to the deepest of the map's liquid under it, over its box), drawn by our water, lava
// or slime, each kind by its named row.
//
// - THE POOL'S SITE (`pool_site`), read off the map once: how deep its liquid goes (the map's
//   own leaves marched down from the top), how much of the dome over it is the sky, and the
//   share of the open map's wind that reaches it: rays from over the pool, level and climbing,
//   marched through the map's leaves to the sky or a wall. A ray that reaches the sky low down
//   and from the way the wind blows is a window or a doorway the wind comes in by; the sky
//   overhead lets a little down into a courtyard. A pool in a closed hall gets none of the wind:
//   only the room's faint stir and the chop the game asks for (`LiquidRows::chop`: the rings of
//   whoever swims in it, turned back off its walls) move it.
// - THE WIND (`liquid_world`'s `wind`, `from`: the air's sv_wind and sv_wind_dir) times each
//   pool's share is the air its waves are grown from (water::lay_waves's own wind).
// - THE ROOM'S LIGHT (`light_rooms`): what the map's lightmaps say the pool's bed is lit by (the
//   light probe, kits/brush/light_probe.hpp), floored like the walls, so the water's own colour
//   is the room's light in it and never the day's outside.
// - THE SUN ON THE WATER (`light_pools_by_sun`): the share of each pool the sun itself reaches,
//   the way to it marched through the leaves, for the caustics and the shafts.
//
// ge:summary A classic map's water, lava and slime tops made bodies of our water and liquids
// ge:keywords level_lava_lamps lava-flicker move_liquids
// ge:keywords bsp brush liquids water lava slime body volume hull v2 add_bsp_liquids
// ge:keywords pool-site pool_site wind-exposure shelter still-pool depth room-light light_rooms
// ge:keywords water-pace pool-pace r_water_speed relay_liquid_pace slow-water
// ge:keywords pool_in_view pool_may_show pool_surface pool_in_set mirror-pick
// ge:skill brush water render
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "gpu/device.hpp"
#include "render/liquid.hpp"
#include "render/water.hpp"
#include "water/world.hpp"

namespace ge::brush::app {

struct BspDraw;  // brush/app/bsp_draw.hpp

struct LiquidRows {
  std::string water = "water", water_look = "nordic-clear";  // the liquid's row, the water's look
  // The look of a water the map draws opaque (LiquidPatch::alpha 1). Clear as the rest: under
  // water the classic games see as far as through air (a tint, no fog), and a swimmer judges the
  // water from inside it; a silty look ("muddy-river") left the eye in the dark a metre down.
  std::string opaque_water_look = "nordic-clear";
  std::string lava = "lava", slime = "slime";  // rows of water/liquids.hpp
  double least_depth = 0.5;  // m: a pool's volume reaches at least this far under its top
  // degrees C: the melt, cooler than a basalt's 1150 so its light sits among the torch-lit rooms
  double lava_core = 1000;
  // How much of a black body's glow the melt gives off: far under a real melt's 0.9, so the lava
  // glows among the map's own light, orange, its crust and cracks to be seen in it (at 0.05 a dark
  // map's melt was past what the picture holds: pink-white and flat).
  double lava_emissivity = 0.006;
  // A lava pool less than this wide (m, `pool_width`) is bare melt, a little hotter for the skin it
  // cools under: one plate of crust would lie over it from side to side, a dark floor.
  double lava_narrow = 0.75, narrow_core = 1200;
  // The slime's fumes: how high they stand and how thick they are, as shares of its row's own
  // (a classic map's slime sits in small rooms, where a row's full fumes fill the view).
  double slime_fume_height = 0.5, slime_fume_density = 0.6;
  double lava_ropes = 0;    // the ropy folds on the crust (0 none: at this scale they alias)
  double lava_rough = 0.7;  // the crust's roughness: a dull, ash-dusted crust, not a glassy one
  // The slime drawn murky and grimy (a dark green ooze, scummed, dirtied, things afloat, a faint
  // glow) like the classic maps', not the toxic row's bright opaque green; false: the row's look.
  bool murky_slime = true;
  // Each pool of slime the colour its map paints it (`paint_of`), not `slime_grime`'s.
  bool slime_painted = false;
  struct Grime {
    double murk = 1;       // how thick the ooze is to see into: 0 clearish, 1 murky, 2 opaque
    double scum = 0.35;    // the share a scum covers
    double grime = 0.8;    // 0..1: silt and rot mottled dark over it
    double debris = 1.5;   // floating bits a square metre
    double film = 300;     // nm: an oily sheen's thickness (0 none)
    double bubbles = 1.5;  // bubbles a square metre a second
    double glow = 0.4;     // its own light, a share of `light`
    // Its light, cd/m^2, and what the ooze takes of the light in it (K, 1/m): a dull yellow-green
    // no brighter than the lamps' light on it, so the scum and the grime show.
    water::Rgb light{0.3, 0.6, 0.025};
    water::Rgb absorb{45, 24, 190};
  } slime_grime;
  // The light of a room round a roofed pool whose bed has no lightmap, a share of a white face's
  // by day.
  double room = 0.3;
  // The share of the light found on a water's bed that lights the water: under 1 for a game that
  // paints its water without its map's light (a night's sea no paler than its shore).
  double water_lit = 1;
  // The slope of a still pool's own stir (the room's draughts, a drip, the warmth): the water is
  // never quite glass, but close.
  double stir = 0.004;
  // The chop's rms slope (render/water.hpp's WaterDraw::chop): the short waves a pool in use keeps
  // running every way, its rings turned back off the walls; 0 a pool no one ever swims in.
  double chop = 0;
  // The chop's shortest waves, m (render/water.hpp's WaterDraw::chop_shortest): a pool's chop is
  // the swell left over from the last swimmer, so the quick ripples under 20 cm, which run 3 to 6
  // times a second and read as wind, are left out.
  double chop_shortest = 0.2;
  // A water shallower than `murk_depth` m (0: none is) holds `murk`, the more the shallower it is:
  // a look clear to the bottom of a deep pool leaves one a hand deep unseen.
  double murk_depth = 0;
  water::Constituents murk{};
};

// The rows a map of `family` is drawn with: the defaults are a version 29 map's. A 38 or a 46 map's
// lava glows a fifth of it (their pools lie in small rooms and are looked down on). A 46 map's
// water is clear to the bottom of a deep pool, its bed lit and coloured as the map paints it, and
// its slime a bright green ooze that lights itself.
LiquidRows rows_of(Family family);

// About how wide a pool is, m: a straight channel its width, one that runs in a ring twice that, a
// square pool half its side.
double pool_width(const LiquidPatch& p);

// The colour a map paints a pool's top (linear light): its texture's, the bright texels counting
// for the most.
water::Rgb paint_of(const Scene& scene, const LiquidPatch& p);

// How much of the melt's and its haze's glow a family's lava shows (`rows_of`, bsp_fog.hpp).
constexpr double lava_share(Family family) {
  return family == Family::v38 || family == Family::v46 ? 0.2 : 1.0;
}

// What the map says of a pool, worked out once (`pool_site`).
struct PoolSite {
  double depth = 0;     // m: the deepest the liquid reaches under its top
  double sky = 0;       // 0..1: the share of the dome over it (weighed toward overhead) that is sky
  double upwind = 0;    // 0..1: the share of the low rays toward the wind that reach the sky
  double exposure = 0;  // 0..1: the share of the open map's wind on the water
  double light[3] = {0, 0, 0};  // the lightmaps' light on its bed (0..1 a channel); < 0: none
  // Open air under its water somewhere (no bed: a pool a player drops through to a room below),
  // so its underside is seen from there (render/water.hpp's WaterDraw::open_below).
  bool open_below = false;
  water::Rgb paint{};  // a slime's own colour (`paint_of`), where the rows paint it
};

struct LiquidWorld {
  water::World world;
  std::vector<Kind> kinds;   // a body's: kWater, kSlime or kLava
  std::vector<double> open;  // the share of its surface the sky is over (open_sky_of)
  std::vector<PoolSite> sites;
  std::vector<LiquidPatch> patches;         // each body's top, as the map gave it
  std::vector<render::LiquidCover> covers;  // where each body's air stands (`air_cover`)
  double sun[3] = {0, 0, 0};                // the sun the pools' sunlit shares were last found for
  double wind = 0, from = 0;  // the open map's air the waves were laid under (m/s, rad)
};

// WHERE A POOL'S AIR STANDS (render/liquid.hpp's LiquidCover): a grid over its box, cells at least
// kCoverLeastM across (at most render::kLiquidCoverSide a side), open where the map has its liquid
// just under the level and nothing solid over it for kCoverLidM. A walkway, a pillar or a bank
// inside the box is closed, and so is a bridge low over the liquid (e1m1's walkways stand a hand
// over its slime), so the fumes and the heat over the liquid never stand on a floor above it.
inline constexpr double kCoverLeastM = 0.25;
inline constexpr double kCoverLidM = 1.0;
render::LiquidCover air_cover(const Map& map, const LiquidPatch& patch);
// HOW HIGH A HAZE STANDS over a pool (render/fog.hpp's FogVolume::cover): on air_cover's grid,
// each cell's room up to the first solid over the liquid (looked for up to `top_m` + `bleed_m`),
// the least of it within `bleed_m` round the cell (a grate's slits take their slab's), less
// `bleed_m`, the depth a haze shows past its top as the frame's fog cells draw it. A floor laid a
// hand over lava or slime leaves none under it; an open pit, the whole height. No liquid: 0.
struct HazeCover {
  int nx = 0, nz = 0;
  std::vector<uint8_t> cells;  // render::fog_cover_cell's, x fastest
};
HazeCover haze_cover(const Map& map, const LiquidPatch& patch, double top_m, double bleed_m);
// The share of the points over a pool's top from which straight up is the sky (a leaf of sky
// before any wall), on a grid of up to 8 x 8 over its box.
double open_sky_of(const Map& map, const LiquidPatch& patch);
// The pool's depth, whether open air lies under it, its sky, its share of the wind from `from`
// (rad, the bearing it blows from) and its bed's light, read off `map`.
PoolSite pool_site(const Map& map, const LiquidPatch& patch, double from);

// One light over each pool of lava or slime that several patches make (a channel round a walkway,
// drawn as rectangles): the sky's share and the bed's light, by area. Each its own, the rectangles
// showed as strips.
void share_pool_light(LiquidWorld& lw);

// The share of a pool's top the sun reaches along `sun` (unit, toward it): points on a grid over
// it from which the way to the sun meets the sky before a wall.
double pool_sunlit(const Map& map, const LiquidPatch& patch, const double sun[3]);
// Each water body's sunlit share (render/water.hpp's set_water_sunlit) for the sun along `sun`,
// found again only when it has moved half a degree: the caustics and the shafts only where the sun
// reaches the water, never in a wall's shade under the open sky.
void light_pools_by_sun(render::Water& water, const Map& map, LiquidWorld& world,
                        const double sun[3]);
// The most pieces of water a map is drawn with. A pool is one piece where its box is filled, else
// the rectangles its tops make: past 80 in a room of pillars (e2m2, base2). A piece left out shows
// the floor under it bare.
inline constexpr int kPoolBodies = 128;
// What is in a water `depth` m deep that has `look`: silt where it is shallower than the rows'
// `murk_depth`, so ankle-deep water still reads as water; nothing (the look as it is) in any other.
std::optional<water::Constituents> thin_water(const std::string& look, double depth,
                                              const LiquidRows& rows);
// The bodies (at most kPoolBodies of water, the largest), each under its share of
// `wind` m/s from `from` (rad: the bearing it blows from; the air's sv_wind and sv_wind_dir).
LiquidWorld liquid_world(const Scene& scene, const LiquidRows& rows, double wind = 3,
                         double from = 4.7);
// The waves laid again under another wind (the air's cvars changed), into the passes.
void relay_liquid_wind(gpu::Device& device, render::Water& water, LiquidWorld& world, double wind,
                       double from);
// The pools' pace changed (Options::water_pace, r_water_speed): every water body restaged at it.
void relay_liquid_pace(gpu::Device& device, render::Water& water, const LiquidWorld& world,
                       double pace);
// The lava and slime pools a map raises or drains (LiquidPatch::model) laid where their models
// stand in `draw` (set_movers), in `world` and in the pass that draws them; a hidden model's is not
// drawn.
void move_liquids(const BspDraw& draw, render::Liquids& liquids, LiquidWorld& world,
                  const LiquidRows& rows);
// The lava's lights at the brightness of the lake under each as it is drawn (a bubble bursting, a
// plate closing over), into `draw.lava_levels` for the next frame's lights; those farther from
// `eye` (m) than they are seen to flicker stand at 1.
void level_lava_lamps(BspDraw& draw, const render::Liquids& liquids, const LiquidWorld& world,
                      const LiquidRows& rows, const double eye[3]);
// The same for a frame the living light lights (bsp_living.hpp): the pieces of lava its field
// knows, each at the brightness of the lake there, into `draw.living->glows`.
void level_lava_glows(BspDraw& draw, const render::Liquids& liquids, const LiquidWorld& world,
                      const LiquidRows& rows, const double eye[3]);
// The player's amounts (Options::lava_bright, r_lava_bright; Options::slime_fumes,
// r_slime_fumes) staged on the lava and slime bodies before a frame prepares them: the melt's
// glow as a share of `rows.lava_emissivity`, the fumes' height as a share of the rows' (0: none).
void relay_liquid_amounts(render::Liquids& liquids, const LiquidRows& rows, double lava_bright,
                          double slime_fumes);
// The light the slime bodies give off staged at `gain` times the rows' where it stood at `was`
// times (bsp_sky.hpp's `own_light_gain`); the melt's goes by relay_liquid_amounts' `lava_bright`,
// which is staged whole each frame, and the fumes take theirs in the frame's own light already.
void relay_own_light(render::Liquids& liquids, double was, double gain);
// The room's light round the pools (each its bed's light off the lightmaps, else `rows.room`),
// floored like the walls (bsp_draw.hpp's `minlight`, in the lightmaps' units, times the
// renderer's brightness): sqrt(light^2 + (minlight brightness)^2).
void light_rooms(render::Water& water, render::Liquids& liquids, const LiquidWorld& world,
                 const LiquidRows& rows, double minlight, double brightness);
// Every body into the pass that draws it.
void add_bsp_liquids(gpu::Device& device, render::Water& water, render::Liquids& liquids,
                     const LiquidWorld& world, const LiquidRows& rows);
// The body the eye is in when the map says it is in a liquid (`map`'s leaf at the eye, engine
// metres): the water body whose box holds it, or the nearest over it (a flooded passage beyond
// the top's box); -1 in the air or in lava or slime. render/water.hpp's `prepare_water` takes it.
int eye_water_body(const Map& map, const LiquidWorld& world, const double eye[3]);
// What the map alone says of a pool's surface: the plane y = `level` over `box` (x0, z0, x1, z1,
// m). Made once a pool (it asks every leaf of the map) and kept for those below, asked each frame.
struct PoolSurface {
  static constexpr int kSide = 10;  // samples a side
  std::array<float, 4> box = {};
  double level = 0;
  std::vector<int32_t> clusters;  // of the leaves at it and in the air over it, once each
  std::array<uint8_t, size_t{kSide} * kSide> wet = {};  // 1 where a sample is over the liquid
};
// `air`: how far over it what is drawn with it stands (a lava's shimmer, what it throws up), m.
PoolSurface pool_surface(const Map& map, const float box[4], double level, double air = 0);
// Whether a leaf at the pool's surface or in its air is in the potentially visible set of `eye`
// (engine metres): false, and a wall stands between, whole. True where the map has no visibility
// or the eye is in none of its leaves.
bool pool_in_set(const Map& map, const PoolSurface& pool, const double eye[3]);
// Whether a pool can be on screen at all: false only when its box lies wholly past a side of the
// view, or no leaf at its surface is in the eye's potentially visible set. A frame that shows no
// pool draws no mirror.
bool pool_may_show(const Map& map, const PoolSurface& pool, const float view_proj[16],
                   const double eye[3]);
// How much of the view a pool fills (its solid angle, sr, about): each wet part of it counted
// where `view_proj` (camera-relative metres to clip) shows it and no wall stands between it and
// `eye` (m). 0: out of sight. Which pool a frame's one planar mirror is worth drawing for.
double pool_in_view(const Map& map, const PoolSurface& pool, const float view_proj[16],
                    const double eye[3]);

}  // namespace ge::brush::app
