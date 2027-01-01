// THE WATER'S SURFACE DRAWN (docs/water.md § Drawn, M24g): a body of water from engine/water
// (`water::Body`: its level, its box, the waves laid on it, its optics) drawn over the opaque
// scene, the reflection, the refraction, the colour and the sun's glitter per pixel; and, when
// the eye is under it, the same surface drawn from below.
//
// - THE PASSES: "water.copy" copies the opaque frame's colour and depth (the water reads what
//   is behind it), on a frame some of a body shows (render/scene_copy.hpp), then "water" draws
//   every body into the HDR and motion targets, testing and writing the depth, and "water.below"
//   (the eye under a body) draws that body's surface seen from under it into the `below` targets
//   the view under water (render/underwater.hpp) lays into its picture. They run after the sky and
//   before TAA-U (docs/rendering.md § The frame).
// - THE GEOMETRY: `kWaterLevels`-deep nested squares of kWaterGrid quads round the eye,
//   snapped (no vertex swims), morphed at their seams, the last level's rim out to the horizon;
//   clamped into the body's box. A lake's shore is where the ground stands over the water, and
//   the SHORE'S MASK (`shore_mask`: its outline filled on a grid of at most `kShoreMask` texels a
//   side over its box, grown one texel all round) is where it may be drawn at all, so a lake whose
//   box takes in lower ground beyond its shore (a valley below its outlet, another lake) draws
//   none there.
// - THE WAVES are the simulation's own components (water/waves.hpp), the same formula, so the
//   drawn crest is the one a float rides; the DETAIL components (`detail_waves`) carry the
//   spectrum on from the simulation's shortest wave to a few centimetres, for the pixels alone,
//   and the slope variance past them (`WaterDetail::tail_mss`) is the glitter's roughness.
// - THE GUSTS (`WaterDraw::gusts`): the wind never blows evenly, so the short waves (the detail
//   band and its tail) are raised and laid by a field of gusts drifting downwind (patches of
//   ripples on calmer water, as the wind's puffs write on a lake), and no two stretches of the
//   surface repeat. THE STIR (`stir`): water no wind reaches is never glass, a faint wandering
//   slope. THE CHOP (`chop`, `chop_waves`): nor is water in use: short waves every way, ungusted.
// - THE PICTURE'S TIERS, from the camera: a vertex keeps the waves at least four of its level's
//   spacings long, a pixel the waves at least four pixels long; what each drops becomes
//   roughness, so the far water glints right and never shimmers.
//
// - THE MIRROR: the reflected ray marched in screen space through the depth copy, the sky's own
//   model where the screen holds nothing; or a game's PLANAR MIRROR (`WaterViews`; a classic map's
//   bsp/app/bsp_views.hpp), read where each ray's mirror image lands, the sun glittering only
//   where it shows the sky. THE DAY ON THE WATER (`WaterDraw::daylight`): the sun's and the sky's
//   share on the water itself; a room's own light (`room`) over the rest.
// - FROM BELOW ("water.below"): the same surface and waves, each pixel refracted out by Snell's law
//   (the window, 48.6 degrees round straight up) and read along the bent ray (the game's view up,
//   else marched, else the sky), total internal reflection past it mirroring the water below, the
//   two weighed by the exact Fresnel terms (per colour, over the slopes the pixel loses; the
//   window n^2 as bright as the air), for every body the eye is under (a flooded passage too).
// - THE LIVING SHEET (render/water_sheet.hpp, "water.sheet"): the short waves are a field simulated
//   round the eye, read by a few filtered taps. THE WAKES (`set_water_wakes`) are handed to it. THE
//   NET OF LIGHT it focuses falls on the bed, the shafts and the room (render/water_dapple.wgsl).
// - THE FOAM (`foam_of`, water.wgsl's `foam_at`): whitecaps where the surface folds, surf over
//   the shallows, kept as they drift (the waves' own past, per pixel), drawn as lace; and THE
//   SHORE'S WET BAND (render/water_shore.wgsl), the ground the waves run up darkened, scissored
//   to the slab of the screen it can darken (`Slot::shore_rect`).
//
// ge:summary The water's surface drawn: the snapped rings, the waves, Fresnel, refraction, glitter
// ge:keywords render water surface ocean lake rings clipmap snapped morph fresnel reflection
// ge:keywords refraction ssr screen-space-reflection glitter beckmann slope-variance water-pace
// ge:keywords detail-waves water-copy create_water add_water_body set_water_body set_water_pace
// ge:keywords prepare_water encode_water detail_waves hidden wake rings set_water_wakes kelvin
// ge:keywords shore-mask shore_mask gusts cats-paws stir still-pool planar-mirror planar-reflection
// ge:keywords water-below underside snell-window total-internal-reflection fresnel-exit daylight
// ge:keywords set_water_views water-views foam whitecap jacobian fold surf foam-trail lace
// ge:keywords wet-band shore-wet run-up swash foam_of chop chop_waves ambient-ripples pool-chop
// ge:keywords used-pool set_water_up_view snell-rim dispersion water-quality shore_rect
// ge:skill render water
// ge:test tests/render_water_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/pool_light.hpp"
#include "render/scene_copy.hpp"
#include "render/water_sheet.hpp"
#include "render/water_views.hpp"
#include "water/waves.hpp"
#include "water/world.hpp"

namespace ge::render {

inline constexpr uint32_t kWaterGrid = 64;  // a level's quads a side (water.wgsl's override)
inline constexpr int kWaterLevels = 12;     // at most
// m: how far past the top's box the underside is laid (water_surface.wgsl's kUnderReach).
inline constexpr double kWaterUnderReach = 6;
inline constexpr int kWaterDetailWaves = 32;   // the detail components
inline constexpr int kWaterChopWaves = 16;     // the chop's components
inline constexpr int kWaterBodies = 8;         // bodies a Water draws
inline constexpr double kWaterUpNear = 0.05;   // m: the view up's near plane (its depth's scale)
inline constexpr int kWaterRings = 512;        // a body's wake rings drawn (the newest)
inline constexpr double kWaterlineBand = 0.5;  // m over a level an eye is at its waterline
inline constexpr int kShoreMask = 1024;        // a lake's shore mask's texels a side, at most
inline constexpr double kShoreTexel = 0.5;     // m: the finest texel

inline constexpr double kDetailShortest = 0.04;  // m: the detail band's shortest wave
inline constexpr double kDappleTop = 5;          // m over a level its light is thrown

// The detail band past the simulation's waves: components from the laid band's top frequency
// to waves `shortest` m long, and the slope variance of the spectrum from there to `finest` m.
struct WaterDetail {
  std::vector<water::Component> waves;
  double tail_mss = 0;  // the mean square slope past the detail band
  double mss = 0;       // the detail components' own
};
WaterDetail detail_waves(const water::Waves& laid, int count, uint32_t seed,
                         double shortest = kDetailShortest, double finest = 0.004);

// THE CHOP: `count` components from waves `longest` m long down to `shortest` m, each the same
// share of the mean square slope `rms_slope`^2 (spaced evenly in the log of the length, so each
// octave carries the same slope: a saturated band), headed every way (stratified round the
// circle, shuffled against the lengths) and moving on the capillary-gravity dispersion.
std::vector<water::Component> chop_waves(double rms_slope, int count, uint32_t seed,
                                         double longest = 1.2, double shortest = 0.05);

// WHICH OF THE GRID a body needs. Every vertex is held inside the body's box, so a level off the
// box, or its rows of quads off it, collapse to lines on its edge; and once one level's square
// holds the whole box, every coarser one lies wholly under it. A pool a few metres across asks for
// one or two levels and a share of their rows, the open sea for all of them.
struct WaterLevels {
  struct Rows {
    uint32_t level, first, count;  // the level's quads from row `first`, `count` rows
  };
  std::array<Rows, kWaterLevels> at{};
  int count = 0;
};
// `levels`: each level's square, its corner x, z and its quad (m), the finest first, `count` of
// them (WaterGpuBody::levels); `box` x0, z0, x1, z1 (m).
WaterLevels water_levels(const float (*levels)[4], int count, const double box[4]);

// How a body is drawn, beside what engine/water says of it.
struct WaterDraw {
  double base_spacing = 0.5;  // level 0's quad, m
  int levels = 9;             // ≤ kWaterLevels
  double rim = 40;            // the last level's rim pushed out this many times its distance
  double refraction = 0.04;   // how far the normal bends the view into the water
  double calm_mss = 2e-4;     // a calm surface's own roughness (the capillary ripples)
  uint32_t seed = 7;          // the detail components' directions and phases
  // Under a roof (a cave's pool, a hall's): the share of the dome the surface sees the sky
  // through (its reflection, the sun and the sky's light), and the room's own light round it, a
  // share of a white face's luminance under the open day, over the rest.
  double open_sky = 1;
  double room = 0;
  // The share of the sun's and the sky's light on the water itself (its colour and glitter); < 0:
  // `open_sky`'s. A pool in a courtyard sees the sky overhead but the walls keep the sun off.
  double daylight = -1;
  // The share of the surface the sun itself reaches (its caustics and the shafts under it); < 0:
  // the day's share. A courtyard's pool under the open sky may lie in a wall's shade.
  double sunlit = -1;
  double stir = 0;   // a still surface's own wandering slope (rad, about): 0 glass
  double gusts = 0;  // 0..1: how strongly the gusts' patches raise and lay the short waves
  // The whitecaps, the surf and the line at the shore (`foam_of`). OFF by default: their look is
  // not signed off yet, so a game or a lab that wants them turns them on.
  bool foam = false;
  bool wet_band = true;  // the shore darkened where the waves run up it
  // The chop's rms slope (rad): the short waves a body in use keeps running every way
  // (`chop_waves`); 0: none (a wild lake no one swims in), about 0.05 a pool people jump into all
  // day.
  double chop = 0;
  // The chop's shortest waves, m (`chop_waves`' `shortest`): the shorter, the faster the fastest of
  // them run (a 5 cm ripple about 6 times a second, a 20 cm one under 3). A pool left alone keeps
  // only the longer, slower swell of what was stirred in it.
  double chop_shortest = 0.05;
  // The water's own pace (`set_water_pace`): its waves, chop, stir and gusts run at this share of
  // their real speed, 1 a real water's. The wakes and the rain's rings keep the real clock (they
  // start at a moment the game hands in). A game whose rooms are small slows a hall's pool, whose
  // real swell reads hurried at that scale.
  double pace = 1;
  // The water hangs over open air somewhere under its floor (a pool with no bed a player drops
  // through): seen from under its floor its underside is drawn ("water.underside",
  // render/water_underside.wgsl), the same waves at the floor, mirroring what lies under it and
  // seen through up to its top.
  bool open_below = false;
};

// A body's SHORE MASK: 255 where it may be drawn, under 128 where not, row-major from its box's
// (x0, z0) corner, each texel `texel` m a side; the lake's outline filled even-odd and grown by one
// texel. Past it the texels fall from 127 to 0 over `kShoreReach` m: how near the water the ground
// is, for the shore's wet band.
// A body with no outline (an ocean, a volume) is one texel, drawn everywhere.
struct ShoreMask {
  int cols = 1, rows = 1;
  double texel = 0;
  std::vector<uint8_t> texels{255};
};
ShoreMask shore_mask(const water::Body& body);

// THE FOAM a body's waves make (docs/water.md § Foam): a crest whose surface folds (the Jacobian of
// the horizontal motion of the waves `waves` lays and the `detail` band's, down to `kFoamShortest`
// m, under `fold`) breaks white, and a wave over 0.78 of the depth surfs.
// `wind` is the wind at 10 m that grew the sea (`water::wind_of`), `cover` its whitecap cover
// (`water::whitecap_cover`, the share of the face white, the trails included), and the fold is
// set so the crests breaking now are `kFoamActive` of it (the waves' slopes taken as Gaussian);
// the foam drifts downwind at `drift` m/s. The run-up is how far over the level the waves wet the
// shore (a calm lake's lap included).
inline constexpr double kFoamActive = 0.15;   // the share of the cover that is crests breaking now
inline constexpr double kShoreReach = 12;     // m past a lake's shore its wet band may lie
inline constexpr double kFoamShortest = 1.5;  // m: the shortest wave that folds (faded in to 3 m)
struct WaterFoam {
  double wind = 0, cover = 0;
  double fold = -1e9;      // J under this breaks; far under -1 when nothing can
  double sigma = 0;        // the Jacobian's spread about 1 (its trace's standard deviation)
  double drift = 0;        // m/s downwind
  double hs = 0;           // the laid band's significant height, m
  double runup = 0;        // m over the level
  double fold_length = 0;  // m: the wavelength the folds' slopes weigh most (0: no sea)
};
WaterFoam foam_of(const water::Waves& waves, std::span<const water::Component> detail = {});

struct WaterGpuBody {
  float info[4];
  float box[4];
  float grid[4];
  float rough[4];  // the tail's slope variance, the calm surface's, refraction, the open sky
  float c[4], kd[4], deep[4], emission[4];
  float wake[4];  // rings, their life (s), the shortest wave kept (m), the viscosity (m^2/s)
  float air[4];   // the day's share on the water, the stir's slope, the gusts, the wind (m/s)
  float sun[4];   // the share of the surface the sun reaches (the caustics, the shafts), the pace,
                  // the floor (world m: the underside's level), the mirror's share (WaterPick)
  // The mirror (0 none, 1 over, 2 under, -1 no reflection), the view up's share, the wind's heading
  // (sin, cos)
  float view[4];
  // The foam (`foam_of`): the fold's threshold on the Jacobian, the whitecap cover, its drift x, z
  float foam[4];
  float surf[4];  // the laid band's Hs (m), the run-up (m), the folds' wavelength (m), sigma
  // THE SHEET it reads (render/water_sheet.hpp): the window's centre x, z (world m), its first
  // layer, 1 its own, 2 with roofs over some of it (0: another level's, its sea alone)
  float sheet[4];
  float cells[4];  // the fine texel, the wide one, the two ripple tiles' (m)
  float chop[4];   // the chop's slope variance a unit of ln k, its range of ln k, 0
  float wind[4];   // the wind waves' the same, the net's light: 1 the sun's, < 0 a lamp's share, 0
  float key[4];    // the key light's way down through the water (unit), its softness
  float room[4];   // the plan (x0, z0, x1, z1) of every body its dapples are drawn for
  float up_view_proj[16];
  float levels[kWaterLevels][4];
  PoolGpu pool;  // the living light on it (`set_water_light`)
};

// THE WATER'S QUALITY (a game's ladder stop, read by `prepare_water` each frame, every body):
// the chop in the sheet or not (off: the stir and the laid waves alone, a stiller surface), the net
// of light on the bed and its shafts under the surface or not, the reflection read (the game's
// planar mirror, else the screen marched) or, off, a glance at the scene in its place (ten strides,
// `glance_scene`), the shore's wet band and the light thrown on the room drawn or not. Each is a
// uniform or a draw left out: no pipeline.
struct WaterQuality {
  bool chop = true;
  bool sunlight = true;
  bool reflect = true;
  bool shore = true;  // the shore's wet band (render/water_shore.wgsl)
  // The light the water throws on the walls and the ceiling over it (render/water_dapple.wgsl).
  bool dapples = true;
  // What the water MIRRORS may be read off the finished screen, with whoever and whatever stands
  // in the room in it. Off (a competition's rules): only the game's planar mirror and the room's
  // cube (`set_water_probe`), which show what the game drew in them, else the room's light and the
  // sky; from under the water, where the cube is not bound, the water's own light. What is seen
  // THROUGH the water stays. A slime's own switch is `Liquids::reflections`.
  bool screen = true;
  // SNELL'S WINDOW seen from under the surface. Off (a competition's rules): nothing over the water
  // is read, no view up, march or sky, so nobody there shows, not as a shade either; the surface is
  // a clean mirror of the water below at every angle, in its waves, lit by what falls on each spot
  // of it from over the water (water_surface.wgsl's `shut_light`, off the body's grid of light).
  // The top seen through a pool's floor closes too. The game's view up is not wanted
  // (`wants_view_up`). Who and what the mirror shows is the game's: the picture it hands in, and
  // `screen`.
  bool window = true;
};

struct Water {
  wgpu::BindGroupLayout layout, under_layout;  // `Slot::group`'s and `Slot::under_group`'s
  uint32_t p_shore = 0, p_dapple = 0;
  // The surface from above: every body's, and a `quiet` one's.
  uint32_t p_draw[2] = {};
  SceneCopy scene;  // the opaque frame's colour and depth, when a body shows ("water.copy")
  wgpu::Buffer indices;
  struct Slot {
    WaterGpuBody staged{};
    WaterDraw draw;
    wgpu::Buffer uniform, waves;
    // Its shape (hulls, shore, depth), the key of it, its wind waves past the laid ones (their
    // slope variance, their range of ln k) and its rings still alive: what a sheet is made of.
    water::Body outline;
    uint64_t outline_key = 0;
    double wind_band[3] = {0, 0, 0};
    std::vector<water::Ring> alive;
    wgpu::Texture shore;  // its shore mask (`shore_mask`, R8)
    wgpu::TextureView shore_view;
    // What the surface from above reads, and what it reads from under it: neither holds the other's
    // own views, so each fits the 16 sampled textures a stage a browser allows.
    wgpu::BindGroup group, under_group;
    int mirror_set = -1, up_set = -1;  // the views `group` binds (`water_view_set`)
    // THE SHORE'S BAND ON SCREEN (prepare_water): every pixel it may darken lies in a slab, the
    // body's box (grown by kShoreReach when it has a shore mask) from 5 cm under its level to 1.3
    // times its run-up over it, so its full-screen triangle is scissored to the slab's corners'
    // rectangle (x, y, width, height in pixels; a width of 0 draws none: no band, or none seen).
    double shore_grow = 0;
    uint32_t shore_rect[4] = {0, 0, 0, 0};
    // This frame's: it draws the light its sheet's bodies throw on the room round them
    // (`WaterQuality::dapples`), the eye over them. One of a sheet's bodies draws it for all.
    bool dapples = false;
    size_t dapple_box = 0;    // its box among the scene copy's (scene_copy.hpp's draw_shown)
    bool hidden = false;      // the caller's switch: not drawn (a lab's dry picture)
    bool shown = true;        // this frame's: not hidden and seen from over its level
    bool under = false;       // this frame's: the eye is in the water and under this body's level
    bool from_under = false;  // this frame's: its underside is drawn, the eye in the air under it
    // m: a volume's lowest hull floor (an eye under it is not in it); open water has none
    double floor = -1e300;
    // This frame's: its surface may be on the screen (its box, grown by what its waves, its
    // splashes and its shore reach past it, meets the frustum). Drawn only then: a pool behind the
    // camera costs no copy of the scene, no grid and no full-screen shore band.
    bool seen = true;
    // This frame's: no whitecaps or surf on it, so it is drawn by a pipeline built without their
    // code (water.wgsl's kQuiet).
    bool quiet = false;
    // This frame's: the grid the top (and its other face from below) needs, and the underside's,
    // laid kWaterUnderReach past the box.
    WaterLevels top_levels, under_levels;
    double tall = 0;                // m: its waves' significant height
    float veil[4] = {0, 0, 0, 0};   // the fog a view under it looks through (water::Optics)
    float shaft[4] = {0, 0, 0, 0};  // what it turns of a sunbeam toward the eye, /m
    double mss =
        0;  // the surface's mean square slope: the laid waves', the detail's and the tail's
    // The water's clock when the first wake ring handed in is done (set_water_wakes: hand them in
    // again then), and the wakes' body they were of.
    double rings_until = 1e300;
    int rings_body = -1;
  };
  std::vector<Slot> bodies;
  // The moving water (render/water_stream.hpp): this frame's mesh and the bodies' optics.
  struct Streams {
    wgpu::BindGroupLayout layout;
    uint32_t p_draw = 0;
    wgpu::Buffer vertices, indices, optics;
    uint64_t vertex_bytes = 0, index_bytes = 0;
    uint32_t count = 0;  // indices
    wgpu::BindGroup group;
  } streams;
  // The surface from below ("water.below"): rgb its light, a its distance from the eye (m; 0 none);
  // and the share of it that is the water's own light (total internal reflection with nothing to
  // mirror), which the view under water fills with its veil.
  uint32_t p_below = 0;
  uint32_t p_underside = 0;  // a body's underside from the air under it (WaterDraw::open_below)
  wgpu::Texture below, below_veil;
  wgpu::TextureView below_view, below_veil_view;
  std::array<WaterViews, kWaterViewSets> views;  // the game's (set_water_views)
  WaterViewPicker picker;                        // whose they are (pick_water_views)
  wgpu::Texture blank_colour, blank_depth;       // 1 x 1 stand-ins where a game hands in none
  wgpu::TextureView blank_colour_view, blank_depth_view;
  // The room round the eye (render/room_probe.hpp; set_water_probe), else a 1-texel blank cube.
  wgpu::Texture probe_blank;
  wgpu::TextureView probe_blank_view, probe_view;
  WaterSheets sheets;              // the simulated surfaces ("water.sheet")
  WaterQuality quality;            // the caller's, each frame
  uint32_t width = 0, height = 0;  // the targets' (create_water_targets)
  int eye_under = -1;  // this frame's: the body the eye is under (render/underwater.hpp), or -1
  int eye_near = -1;   // this frame's: the body the eye is just over (its waterline), or -1
};

// The pipelines into the manifest.
void create_water(gpu::Device& device, gpu::PipelineSet& pipelines, Water& water,
                  const wgpu::BindGroupLayout& frame);
// The scene's copies at the targets' size (again when the targets change).
void create_water_targets(gpu::Device& device, Water& water, const FrameTargets& targets);
// A body to draw (its waves, box, level and optics read now); its index.
int add_water_body(gpu::Device& device, Water& water, const water::Body& body,
                   const WaterDraw& draw = {});
// The share of body `index`'s surface the sun reaches now (WaterDraw::sunlit), as the sun moves.
void set_water_sunlit(Water& water, int index, double share);
// The body read again (a lake whose waves were laid again, a new look).
void set_water_body(gpu::Device& device, Water& water, int index, const water::Body& body);
// The living light on it this frame (render/pool_light.hpp), in place of `WaterDraw::room`; kept
// over `set_water_body` until it is set again. An empty PoolGpu: `room` again.
void set_water_light(Water& water, int index, const PoolGpu& light);
// The body's pace (`WaterDraw::pace`) changed: its waves staged again at it (a phase jump once).
void set_water_pace(gpu::Device& device, Water& water, int index, const water::Body& body,
                    double pace);
// The body's wake rings (water/wake.hpp: the rings of `body` in the world's `wakes`, the newest
// kWaterRings of them still alive at `now`, the water's clock), drawn as the simulation sums them;
// again whenever rings are set off, and when the first of those handed in is done
// (`Slot::rings_until`), so nothing loops over rings that add nothing. A body going in leaves the
// dip and the rings, no foam.
void set_water_wakes(gpu::Device& device, Water& water, int index, const water::Wakes& wakes,
                     int body, double now = -1e300);
// The game's planar mirror and view up for one level of water, the set `set` of them (WaterViews;
// again whenever they are made anew, as at a resize, or are of another body; a default WaterViews
// takes them away). render/water_views.hpp's `pick_water_views` says whose to draw.
void set_water_views(gpu::Device& device, Water& water, const WaterViews& views, int set = 0);
// The room's cube (render/room_probe.hpp) the surface marches where its reflected ray's image falls
// off the planar mirror's picture; the bodies' groups made again when it changes. nullptr: none.
void set_water_probe(gpu::Device& device, Water& water, const wgpu::TextureView* cube);
// The view up's matrix alone (WaterViews::up_view_proj), each frame its camera moves.
void set_water_up_view(Water& water, const float up_view_proj[16], int set = 0);
// `prepare_water`'s eye: worked out from the bodies' boxes and levels, or the body the game says
// it is in (a classic map's leaf at the eye: bsp/app/bsp_liquids.hpp's eye_water_body; -1 the
// air). `kEyeInWater`: in water that has no surface of its own (a drowned passage under a wall, a
// pipe between two pools): the nearest body whose water reaches as deep, so the way through never
// shows dry between them.
inline constexpr int kEyeFromBoxes = -2;
inline constexpr int kEyeInWater = -3;
// The body the eye is under, -1 none, by that rule.
int water_body_round(const Water& water, const double eye[3], int eye_in);
// The levels round this frame's eye, uploaded; a body seen from under its level is not drawn
// from above: the eye is under it (`Water::eye_under`), and "water.below" draws its underside and
// every other body's whose level is over the eye and whose water reaches down to it
// (`Slot::under`).
void prepare_water(gpu::Device& device, Water& water, const FrameView& view,
                   int eye_in = kEyeFromBoxes);
// "water.sheet", "water.copy", "water" (the still bodies, then the moving water) and "water.below".
void encode_water(const Water& water, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                  const FrameGroup& frame);

}  // namespace ge::render
