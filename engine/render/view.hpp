// WHAT A FRAME LOOKS AT, AND FROM WHERE: the `FrameView` a game extracts from its state once a
// frame (plain data; the renderer never reads the simulation any other way), and the camera's
// matrices built from it.
//
// CONVENTIONS (the world's, stated in engine/core/math.hpp): y is up; a heading is 0 along +z
// and turns clockwise seen from above, toward +x; a pitch is positive looking up. So the world
// is left-handed: the camera's right is up x forward.
//
// THE CAMERA IS AT THE ORIGIN of every matrix here: the GPU works in camera-relative
// coordinates (world minus the eye, in float), so a point 3 km away keeps its millimetres.
// View space looks down -z with x right and y up; the projection is REVERSED-Z with an
// INFINITE far plane (depth 1 at the near plane, 0 at infinity), the depth buffer is cleared to
// 0 and tested `greater`, which spreads float depth's precision evenly over kilometres.
// Matrices are column-major float, as WGSL reads a mat4x4f from a buffer.
//
// The sun is a world direction (toward it), with its elevation and azimuth (a world heading),
// as engine/core/solar.hpp gives them. It is the KEY LIGHT: the one that lights the sky's tables,
// casts the shadows and keys the exposure. At night it is the moon once the moon outshines the
// twilight (`Night::moon_key`, decided by render/night.hpp), and one unit of `sun_illuminance`
// is always the sun's illuminance outside the air (render/night.hpp's `kSunLux`), so the eye's
// adaptation can read how dark a night is.
//
// THE WEATHER in the picture is `FrameView::weather` (`Weather`): how much of the sun's direct
// light the cloud lets through, how much of the dome a grey deck covers (its grey spread from
// the light the clear day would put on the ground, so it follows the hour and the night), and
// the visual range of a fog or a fall, which closes every surface into the sky behind it. The
// default is a clear sky: nothing changes. What a world's weather kinds mean in these numbers is
// the world's (games/fall_line/kits/mountain/app/weather_look.hpp); wgsl/frame.wgsl reads them.
//
// THE REACH a frame is drawn to is `FrameView::reach_m`: past half of it a mist closes every
// surface but the cloud into the sky behind its pixel (the sky under the horizon drawn as the
// horizon's), so a picture that draws less far ends in a bright haze rather than at an edge;
// nothing past it is drawn.
// The default draws to the horizon, unmisted.
//
// THE VALLEY FOG is `FrameView::valley` (`ValleyFog`): a sea of fog lying in the valleys under a
// level top (render/valley_fog.hpp). The default is none.
//
// THE FLAT FOG is `FrameView::flat_fog` (`FlatFog`): one colour of fog in all the air, by the
// distance from the eye, a level's own (a classic map's). The default is none.
//
// THE CLOUD a frame is seen under is `FrameView::clouds` (`Clouds`): up to three layers, each a
// slab of the air (its base and its top, world metres) where a tileable noise passes the cut its
// cover sets, carried by the wind and changing its shape as it goes. render/clouds.hpp draws it
// and casts its shadow, each place its own share of the sun. The default is none.
//
// ge:summary The FrameView a game extracts each frame, and its camera matrices and frustum
// ge:keywords render frame-view camera view projection reverse-z infinite-far camera-relative
// ge:keywords frustum planes heading pitch fov mat4 inverse sun-direction camera_matrices
// ge:keywords aim_at sky-body look-at-sun look-at-moon
// ge:keywords look_dir sun_direction depth_distance distance-from-depth unproject weather
// ge:keywords overcast deck cloud-cover sun-pass visibility fog flat-light night moon key-light
// ge:keywords cloud-layer clouds heap sheet roll horizon-tilt valley-fog sea-of-fog
// ge:skill render
// ge:test tests/render_view_test.cpp
#pragma once

#include <cstdint>

#include "render/moons.hpp"
#include "render/sky_style.hpp"

namespace ge::render {

// A column-major 4x4 matrix: element (row r, column c) is m[c * 4 + r].
struct Mat4 {
  float m[16];
};

Mat4 mul(const Mat4& a, const Mat4& b);
// The general inverse; the identity's when `a` is singular.
Mat4 inverse(const Mat4& a);
// a * (x, y, z, w)
void transform(const Mat4& a, const float in[4], float out[4]);

// The weather a frame is seen under. The default changes nothing: a clear sky.
struct Weather {
  double sun_pass = 1.0;    // the share of the sun's direct light the cloud lets through, 0..1
  double cover = 0.0;       // the share of the dome the deck covers: 0 clear .. 1 a lid
  double visibility_m = 0;  // the visual range of a fog or a fall, m; 0: the clear air's alone
  double hidden = 0.0;      // 0..1: how much of the deck overhead the snow in the air hides
  // The deck: its tint (luminance 1), how much of the clear day's light on the ground it spreads
  // as its own (an overcast spreads more than the sun lit, a storm's half), and its grey
  // overhead as a share of its grey at the horizon (a deck is darker overhead).
  double deck_tint[3] = {0.86, 0.9, 0.98};
  double deck_light = 1.0;
  double deck_zenith = 0.6;
  // THE WET GROUND (engine/wind/precip.hpp's `Wet`): the share of a surface's water film, 0 dry ..
  // 1 soaked, and of its puddles, 0 .. 1. Read by every world material through wgsl/frame.wgsl's
  // `wet_albedo` and `wet_sheen`.
  double wet = 0.0;
  double puddles = 0.0;
  // THE SNOW'S COVER on what faces up and is open to the fall, 0 bare .. 1 deep (a world that
  // draws its own snow, as a mountain does, leaves it 0), and A FLASH of lightning: its light over
  // the open sky's, a share (engine/wind/precip.hpp's `flash_at`).
  double snow = 0.0;
  double flash = 0.0;
  // THE RAIN reaching the ground, mm/h of liquid (engine/wind/precip.hpp's `rate_of` times the
  // rain share; snow lands silently): a water body open to the sky rings with its drops
  // (water.wgsl's `rain_rings`).
  double rain = 0.0;
};

// ONE LAYER OF CLOUD (render/clouds.hpp): a slab of the air where the noise passes its cover's
// cut; within it a HEAP's top grows into the cell from a flat base, a SHEET thickens about its
// middle.
struct CloudLayer {
  double base_m = 0, top_m = 0;  // world heights of its base and its top, m
  double cover = 0;              // the share of the sky it covers, 0..1
  double cell_m = 1500;          // one cell's span across the wind, m
  double stretch = 1;            // how far a cell is drawn out along the wind
  double heading = 0;            // the heading the wind carries it toward, rad
  double drift_m = 0;            // how far the wind has carried it, m
  double evolve = 0;             // the shape's age in cell lives (the noise's third axis)
  double dome = 1;               // 1 a heap, 0 a sheet
  double density = 0.02;         // the extinction inside a full cell, 1/m
  double shadow_tau = 0;         // the optical depth a full column takes off the sun below
  // Its FORM: how far a heap's top spreads into an anvil (0 none .. 1 a storm's), how deep the
  // detail eats the edge (0.6 a heap's boil, near 0 a lens's smooth skin), how far the detail is
  // combed along the wind (0 none .. 1 ice's hairs), and how far its cells gather into patches
  // with clear sky between (0 none .. 1 islands of cells).
  double anvil = 0;
  double erode = 0.6;
  double fibre = 0;
  double patch = 0;
  // Its LIGHT round the key's disc: the radius its droplets or crystals diffract as (um: a water
  // cloud's about 10, an ice cloud's tens) and their sizes' spread (a share either side: under
  // about 0.2 a corona's coloured rings, over it a plain aureole), and its 22 degree halo's
  // strength (0 none .. 1 a veil of ice's plain ring); and how far the light scattered on in it
  // comes in through its top alone, as a deck's does, so a low sun lights it as little as it
  // lights the ground (0 a heap's, a thin layer's, lit through its sides and edges .. 1).
  double drop_um = 10;
  double drop_spread = 0.35;
  double halo = 0;
  double deck = 0;
  // Its THICKNESS across it: the share of a full cell's extinction (`density`) its thinnest
  // patches keep (1 even all through .. near 0 thin enough to show the sun's disc), the span of
  // a patch in cells, and where this sky's layer stands between thin and thick (-1 all thin ..
  // 1 all thick). The cloud's optical depth, so its shadow too, is the column's times it.
  double thin = 1;
  double thick_cells = 3;
  double thick_bias = 0;
  // Its WARP: how far (in cells, 0 none .. about 1.5) the column's read is pushed about by a
  // second read of the noise, so a cell's outline leans and twists instead of standing round
  // and alike beside its neighbours (a sky of real heaps is never a field of matching domes).
  double warp = 0;
};
inline constexpr int kCloudLayers = 4;
// The frame block's rows a layer (render/clouds.hpp's `cloud_rows`).
inline constexpr int kCloudRows = 6;
// Where the reach's mist begins, as a share of the reach (FrameView::reach_m).
inline constexpr double kMistBegins = 0.5;
struct Clouds {
  int count = 0;
  CloudLayer layers[kCloudLayers];
  double steps = 1;  // the share of the march's full steps taken (the quality ladder's), 0.25..1
};

// A MOON OF ANOTHER WORLD where it stands at the frame's moment (render/night.hpp's `set_moons`
// places a FrameView's MoonSet; render/moons.hpp's kinds).
struct SkyMoon {
  int kind = -1;                 // render/moons.hpp's kind: its shape, surface and haze
  double toward[3] = {0, 0, 1};  // world unit direction toward it
  double elevation = -1;         // rad
  double azimuth = 0;            // world heading
  double radius = 0;             // its long semi-axis's (and haze's) angular radius, rad
  double pole[3] = {0, 1, 0};    // world: its north pole,
  double prime[3] = {0, 0, -1};  //   its 0 N 0 E (toward its planet when locked)
  double surface = 0;            // the full disc's mean luminance at its phase, the sun's
                                 // units a steradian (its albedo over pi, the surge's)
  double lux = 0;                // its light outside the air, lx
  double phase = 0;              // its phase angle, rad (0 full)
};
// THE LIGHTNING a frame is lit by (render/wgsl/flash.wgsl; docs/storms.md § The storm drawn): up
// to four flashes as lamps, each its channel's middle and its reach (half the channel's extent:
// a light spread along a line, not a point), its luminous intensity over the frame (candela, the
// frame's mean; engine/wind/lightning.hpp's `light_of` times `kUnitCandela`), its tint, and the
// optical depth its light crosses to leave its own cloud (a flash inside the cloud lights the
// cloud round it and reaches the ground and the air outside dimmed by the diffusion through it;
// a strike's channel below the base reaches them nearly whole). The default is none.
inline constexpr int kFlashLamps = 4;
struct FlashLamp {
  double at[3] = {0, 0, 0};  // world m
  double radius_m = 0;
  double candela = 0;
  double tint[3] = {0.86, 0.9, 1.0};  // luminance 1: the channel's white, a little blue
  double out_tau = 0;
};
struct Flashes {
  int count = 0;
  FlashLamp lamp[kFlashLamps];
};
// The frame block's rows (two a lamp: where and its reach; its light, pre-exposed, and its
// depth out of the cloud) and the count, `pre` the frame's pre-exposure.
void flash_rows(const Flashes& flashes, double pre, float info[4], float rows[][4]);

// THE NIGHT a frame is seen under (render/night.hpp fills it from where the moon is). The
// default is none: no moon, no stars, no dark sky's glow.
struct Night {
  // The moon: where it stands (rad, a world heading), its illuminance outside the air (the sun's
  // units; 0 while the sun is up, when its light and its sky are nothing beside the day's), its
  // angular radius (0: not drawn), the lit surface's luminance outside the air in the sun's units
  // per steradian (the disc's scale: the phase law shared out over the lit part,
  // render/night.hpp), and the earthlit part's.
  double moon_elevation = -1.0;
  double moon_azimuth = 0;
  double moon_illuminance = 0;
  double moon_radius = 0;
  double moon_surface = 0;
  double earthshine = 0;
  // Its face (world unit vectors: its north pole, 0 N 0 E, 0 N 90 E) and the albedo map's scale
  // (render/moon.hpp: the map's byte over 255 times it is the albedo against the near side's
  // mean).
  double moon_pole[3] = {0, 1, 0};
  double moon_prime[3] = {0, 0, -1};
  double moon_east[3] = {1, 0, 0};
  double albedo_scale = 1;
  // The Earth's shadow on it (render/night.hpp): toward its axis, the umbra's and penumbra's
  // angular radii (rad; 0: none), and the disc's brightest point's light against full sunlight.
  double shadow[3] = {0, 0, 1};
  double umbra = 0;
  double penumbra = 0;
  double eclipse_peak = 1;
  // Whether the KEY LIGHT is the moon: FrameView's sun_* then stand for the moon, and these for
  // the real sun (the moon's bright limb faces it; its sky is drawn beside the moon's).
  bool moon_key = false;
  double sun_elevation = 0;
  double sun_azimuth = 0;
  double sun_illuminance = 1.0;
  // Whether the air's haze is the moon's light scattered (its sky outshines the twilight's).
  bool moon_haze = false;
  // The dark sky (the airglow and the stars too faint to see one by one): its zenith's luminance
  // and the light it gives a level face, the sun's units.
  double dark_sky = 0;
  double dark_light = 0;
  // The moon's direct light on a level face while the sun is the key under the horizon, the
  // sun's units, spread from above (only the key casts shadows).
  double other_light = 0;
  // The stars' sphere: the local sidereal angle and the latitude, rad.
  double sidereal = 0;
  double latitude = 0;
  // Other worlds' moons, placed (render/night.hpp's set_moons): the first `moon_count`.
  int moon_count = 0;
  SkyMoon moons[kMaxMoons];
};

// THE VALLEY FOG a frame is seen over (render/valley_fog.hpp): a sea of fog filling the valleys up
// to a level top, its top waving on a tiled noise and softened over `edge_m`, lit from above by
// the sun and the sky and drawn per pixel at any range, so the ground pokes out of it as islands
// and an eye under its top is in a grey gloom. The default is none (`density` 0).
struct ValleyFog {
  double top_m = 0;          // world m: the top's mean height
  double density = 0;        // 1/m: the extinction inside it (its visual range is 3 / it); 0 none
  double edge_m = 20;        // m: the depth its top thins over
  double wave_m = 12;        // m: how far its top rises and falls on the noise
  double wave_size_m = 600;  // m: the noise's tile across the top
  double drift[2] = {0, 0};  // m/s: the top's waves drift on it (x, z)
  double albedo = 0.85;      // the share of the light on its top it sends back
};

// THE FLAT FOG a frame is seen through: one colour of fog filling all the air alike, thickening
// with the distance from the eye: a surface d m away is `alpha` x (1 - e^-(t^2)) fog, t =
// max(density x d - bias, 0), so the near air is almost clear and the far walls sink into the
// colour; `sky` is the share of it laid over the sky, which is at no distance. Drawn by every
// material through frame.wgsl's `local_fog`, so a surface, a model, a particle and the water fade
// alike (an additive glow fades to black). A level's own fog (a classic map's worldspawn); the
// default is none (`density` 0).
struct FlatFog {
  double density = 0;                  // 1/m; 0 none
  double colour[3] = {0.5, 0.5, 0.5};  // linear, a white face's share of the light
  double alpha = 1;                    // 0..1: the most of a surface it hides
  double bias = 0;                     // density x d less this: the fog begins bias / density m out
  double sky = 0;                      // 0..1: the share of the fog's colour over the sky
  // HOW THICK: the density times this. 1 as the level says, 2 at half the distance.
  double thick = 1;
  // THE LIVING FOG (render/living_fog.hpp; a frame that makes none draws the one colour): the share
  // of the fog's colour that is the light where it lies, the sky by direction, the lamps and the
  // rockets it can see, over `colour`; the share of that light it gives back, its own tint (1 is a
  // white mist, which outshines dark walls); how much its banks thicken and thin it (0..1), their
  // size and drift.
  double live = 0;
  double tint[3] = {0.6, 0.6, 0.6};
  double banks = 0.35;
  double bank_m = 26;
  // How deep a living fog lies over the eye (m), e times thinner at each such height: the sky is
  // seen through that much of it, so it is lost at the horizon with the far walls and shows
  // overhead. `sky` is then the least share over it.
  double overhead_m = 28;
  double drift[3] = {0.35, 0.02, 0.2};  // m/s
};

// THE AIRLINERS OVERHEAD (render/aircraft.hpp): how many flights cross the sky at once, 0 (none,
// the default: a game asks for them) to kMostFlights, dealt off `seed` and the frame's time alone;
// and how long their trails last, 0 (dry air: a short white dash behind each) to 1 (damp: trails
// from horizon to horizon that spread into the cirrus).
inline constexpr int kMostFlights = 12;
struct AirTraffic {
  int flights = 0;
  double trails = 0.6;
  unsigned seed = 1;
};

// THE MOMENT'S LIGHTS ON GAS ALREADY IN THE AIR (render/wgsl/gas_lights.wgsl): the blasts, muzzle
// flashes and passing shots of this frame, so smoke born in the dark brightens while one burns and
// goes dark again after it. Particles that are puffs (render/particles.hpp) and the trails' gas
// (render/strands.hpp) add them to the light they were born with, in the vertex stage; an
// explosion's own ball is lit by its `BlastLight`. No shadow is looked up: a game leaves out a
// light that does not see the smoke. The numbers are engine/bake's `Light`: a white surface facing
// it at d m is `colour` / (d^2 + core^2) of the picture's white, gone at the reach.
inline constexpr int kGasLights = 8;
struct GasLight {
  double at[3] = {0, 0, 0};      // world m
  double colour[3] = {0, 0, 0};  // whites at 1 m
  double core_m = 0;             // the fall-off's near limit
  double reach_m = 0;            // where it has faded to nothing (0: never)
};
struct GasLights {
  int count = 0;
  GasLight light[kGasLights];
};
// The most this light can be at a point `d` m away, whites (its colour's largest channel): what a
// game with more lights than kGasLights ranks them by.
double gas_light_at(const GasLight& l, double d);
// The passes' rows, two a light (where and its core squared; its colour and one over its reach
// squared), the unused ones 0. The count, 0..kGasLights.
int gas_rows(const GasLights& gas, float rows[][4]);

struct FrameView {
  // The eye, world metres, and where it looks.
  double eye[3] = {0, 0, 0};
  double heading = 0;  // rad, the world's convention
  double pitch = 0;    // rad, positive up
  double roll = 0;     // rad, right side down positive (engine/camera's pose); 0 changes nothing
  double fov_y = 1.0;  // vertical field of view, rad
  // THE LENS SHIFTED UP: the view's centre this far above the screen's, in NDC (a share of half
  // the height). A view over a status bar sits its centre in the middle of what the bar leaves
  // (the bar's share of the height), so the world, its effects and a held gun all rise together
  // and a shot still leaves the gun where it is drawn; 0 changes nothing.
  double shift_y = 0;
  double near_m = 0.1;  // the near plane, m
  // The sun: elevation over the horizon (rad) and azimuth (a world heading).
  double sun_elevation = 0.5;
  double sun_azimuth = 3.14159265358979;
  double sun_illuminance = 1.0;  // relative; the sky and every light scale with it
  // The world's y = 0 over the sea, m: where the atmosphere starts.
  double altitude_m = 0;
  Weather weather{};  // the cloud and the fog; the default is a clear sky
  Night night{};      // the moon, the stars and the dark sky's glow; the default is none
  Clouds clouds{};    // the cloud's layers; the default is none
  // THE LAND'S RIDGES, rad: how high round the horizon hills stand between the low air and a low
  // sun (a slope: 0.2 among mountains). While the sun is under them the air near the ground is in
  // their shade, so no glow of haze hangs before a hill the sun is behind. 0: flat land, all of it
  // lit.
  double ridges = 0;
  AirTraffic traffic{};  // the airliners and their trails; the default is none
  // THE SCENE'S OWN LIGHT the eye adapts to: the luminance of the bright emitters filling the
  // view (a lava lake's mean glow, a lit street's), cd/m^2. The exposure keys a white face under
  // the sky or this, whichever is brighter, so a lava lake at night reads as a photograph of it
  // would, not blown out against a dark sky. 0: the sky's light alone.
  double adapt_cd = 0;
  // Whether the frame is shown through a tone curve with a toe: the same as the game's
  // PostSettings::toe. A painted sky, whose colours are the display's, undoes what the post does.
  bool toe = true;

  Flashes flashes{};   // the lightning's lamps; the default is none
  GasLights gas{};     // the moment's lights on smoke in the air; the default is none
  SkyStyle style{};    // the kind of sky (render/sky_style.hpp); the default is the Earth's
  MoonSet moons{};     // the moons over it (render/moons.hpp); the default the Earth's alone
  ValleyFog valley{};  // the sea of fog in the valleys (render/valley_fog.hpp); the default none
  FlatFog flat_fog{};  // one colour of fog in all the air (a level's own); the default none
  // THE DISCS DRAWN LARGER, as through a longer lens: the sun's and the moon's (and every other
  // world's moon's) angular radii against what they would be (1: as they are). Only the discs grow,
  // with the glow a cloud throws off their limbs; their light on the world is the real one's, so
  // the sun's disc shares the same light over its larger face and the moon's keeps its surface's
  // brightness.
  double sun_size = 1;
  double moon_size = 1;
  // THE SKY'S LIFT through a map's sky faces (bsp/app/bsp_draw.hpp's veil: a night lifted to
  // read against lit rooms), multiplied into the sky after it is drawn: the moon's disc, already
  // worked out as the eye sees it, is drawn over it so as to come out as it was. 1: no lift.
  double sky_lift = 1;
  // THE REACH, m: how far the picture draws. Past half of it a mist closes every surface into
  // the sky behind it, all of it by the reach, and nothing farther is drawn; 0: no reach, no mist.
  double reach_m = 0;
  // HOW FAR THIS FRAME'S AIR IS READ, m: a game that knows its frame shows no sky, and nothing
  // hazed farther than this from the eye (a walled level's extent), says so, and the work done for
  // the air beyond is left out (render/sky.hpp's shafts), the picture the same bit for bit. 0: not
  // known, all of it is made.
  double air_reach_m = 0;
  double time_s = 0;  // the frame's time (the renderer reads no clock)
  // THE LAMPS' LIGHT THE EYE HAS ADAPTED TO, lx on a white face (render/lights.hpp): what the
  // local lights round the eye add to the sky's light in the exposure, so a lit street at night
  // is seen as the eye in it sees it rather than at the dark sky's gain. 0: the sky's alone.
  double lamp_lux = 0;
  uint64_t frame = 0;  // the frame's number (TAA's jitter is indexed by it)
};

// The unit direction a heading and pitch look along.
void look_dir(double heading, double pitch, double out[3]);
// The unit direction toward the sun: the KEY light's (the moon's when `night.moon_key`).
void sun_direction(const FrameView& view, double out[3]);
// The unit direction toward the real sun, whichever is the key.
void real_sun_direction(const FrameView& view, double out[3]);
// The view turned to look straight at the real sun or the moon (the night's), whichever is the
// key, the eye and the lens kept: a picture aimed at a sky body at the scene's own hour.
enum class SkyBody : uint8_t { sun, moon };
void aim_at(FrameView& view, SkyBody body);

struct CameraMatrices {
  Mat4 view;           // camera-relative world -> view (a rotation)
  Mat4 proj;           // view -> clip, reversed-z, infinite far
  Mat4 view_proj;      // camera-relative world -> clip
  Mat4 inv_view_proj;  // clip -> camera-relative world
  // The frustum's left, right, bottom, top and near planes in camera-relative world space:
  // (a, b, c, d) with a*x + b*y + c*z + d >= 0 inside, (a, b, c) of unit length.
  float planes[5][4];
};

CameraMatrices camera_matrices(const FrameView& view, double aspect);
// Whether any of the world's box `lo`..`hi` (m) may be on the screen of the camera `m` at `eye`:
// false only when the box lies whole outside one of the frustum's planes.
bool box_in_view(const CameraMatrices& m, const double eye[3], const double lo[3],
                 const double hi[3]);

// How far from the eye, m, lies the surface a depth buffer shows at (ndc_x, ndc_y) (-1..1, y
// up): the point on the near plane through that pixel, scaled out by 1 / `depth` (reversed-z
// with an infinite far plane puts depth at near / distance along the view). Infinity where the
// depth is 0, the cleared sky.
double depth_distance(const CameraMatrices& m, double ndc_x, double ndc_y, float depth);

}  // namespace ge::render
