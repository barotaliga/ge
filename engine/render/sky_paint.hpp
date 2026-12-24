// THE PAINTED SKY: a sky that is a picture of a mood, not a place's air (render/sky_paint.wgsl
// draws it). Some worlds stand under a sky no sun makes: two torn sheets of maroon cloud sliding
// over each other close overhead, a red one with a blaze on one side and soot on the other, a teal
// and rust fog with no edges, rocks hanging in the void over a black skyline. Physical air under a
// real sun never looks like them, at any hour, so a sky type (render/sky_style.hpp) may carry one
// of these in place of its air's picture (`SkyStyle::paint`, on when `on` is over 0).
//
// - ITS COLOURS ARE THE DISPLAY'S: linear, 1 the display's white. What a colour says is what the
//   screen shows, at every hour and whatever the eye's exposure: the type looks the same at noon
//   and at midnight, and a map's lamps can be set against it (`paint_light` its mean).
// - THE BACKDROP: a colour overhead, one at the horizon, one under it.
// - THE SHEETS (up to three, the farthest first): torn cloud on a flat shell close over the eye,
//   lit by nothing but itself: three colours by how thick it is, how much of the sky it covers,
//   how soft its edges, how it is stretched, curled and billowed, and its drift. A sheet may add
//   its light in place of hiding what is behind it, which is how two coloured fogs mix.
// - THEIR HEIGHT (`PaintSheet::height`, m): a sheet shifts against the walls as one walks under it,
//   the lower the more, so the sky stays where it is and does not follow the eye. The eye's place
//   goes in with the drift, so it costs the GPU nothing. What hangs in space stays endlessly far.
// - THE LOBES (up to four): a light in a direction (a blaze with rays), a place where the last
//   sheet gathers (a bank of smoke), or a gap in every sheet.
// - WHAT HANGS THERE: stars, rocks, and balls (a moon's or a planet's disc with a real moon's
//   face), turned together about an axis when the sky `spins`.
// - THE LAND: three ranges of hills or crags at the horizon, the ground under it, and buildings
//   on them (`PaintBuilding`), black against the light behind them.
//
// It costs one full-screen pass and nothing when off; no cloud layer, no star and no moon of the
// frame's is drawn with it.
//
// ge:summary The painted sky: self-lit sheets of cloud, a blaze, smoke, rocks and a skyline
// ge:keywords render sky painted-sky sky-paint paint sheet lobe blaze smoke skyline buildings
// ge:keywords rocks asteroids hour-independent display-colour drift spin paint_rows paint_light
// ge:keywords scrolling-sky classic-sky fog-sky sky-type
// ge:skill render
// ge:test tests/render_sky_paint_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::render {

inline constexpr int kPaintSheets = 3;
inline constexpr int kPaintLobes = 5;
inline constexpr int kPaintBalls = 2;

// A colour of the display's, linear, 1 its white.
struct PaintColour {
  double r = 0, g = 0, b = 0;
};
// The colour a picture's bytes hold (sRGB, 0..255).
PaintColour paint_rgb(double r, double g, double b);

// A SHEET of cloud on a shell one unit over the eye.
struct PaintSheet {
  double strength = 0;          // 0 none .. 1
  PaintColour dark, body, lit;  // where it is thin, its middle, where it is thickest
  double cover = 1;             // the share of the sky it hides; 1 all of it
  double soft = 0.3;            // its edges: 0.05 torn .. 1 none
  bool add = false;             // its light is added to what is behind it
  double cells = 5;             // features to the sheet's height over the eye
  double stretch = 1;           // how much longer than wide they are, along `heading`
  double heading = 0;           // rad
  double curl = 0.3;            // how far it is folded by itself
  double billow = 0;            // 0 smoke .. 1 heaps
  double relief = 0;            // how much its folds stand out
  double contrast = 1;          // over 1: more of it at its darkest and its brightest
  double fine = 0.55;           // how much its fine folds weigh: 0.4 soft fog .. 0.65 torn
  double open = 0;              // 0 .. 1: how far it opens overhead
  double flatness = 4;          // how wide the shell is: over 8 a flat lid, 1 a ball round the eye
  double takes = 0;             // the share of the lobes' light it takes on
  double drift[2] = {0, 0};     // its features' drift a second, along and across `heading`
  double change = 0;            // how fast it turns into another cloud (the noise's tile a second)
  double melt = 0;              // how near the horizon it melts into the backdrop, rad; 0 never
  double pits = 0;              // the share of cells with a pit torn through it: a sponge
  double pit_cells = 1;         // those cells to a feature, in eighths
  double pit_rims =
      0;              // how lit and shaded the pits' rims are; with no pits, how dark its thin edge
  double height = 0;  // how high it hangs over the eye, m; 0 endlessly far: it never shifts
  double seed = 0;
};

enum class PaintLobeKind : std::uint8_t { none, light, smoke, gap };

struct PaintLobe {
  PaintLobeKind kind = PaintLobeKind::none;
  double heading = 0, elevation = 0;  // rad: heading 0 is +z, clockwise from above
  double radius = 0.5;                // rad: where it has fallen to a third
  PaintColour colour;                 // a light's
  double wide = 1;                    // how much wider than high
  double rays = 0;                    // 0 none .. 1: a light's rays, fanned out of it
  double torn = 0;                    // 0 round .. 1: how torn its edge is
  double hard = 2;                    // the power it falls with: 1 a soft glow, 6 a disc
};

// What may be built on the land, a bit each.
enum PaintBuilding : std::uint8_t {
  kDome = 1,       // a dome on a drum
  kBulbTower = 2,  // a tower with a bulb for a head
  kStacks = 4,     // a row of stacks on one foot
  kMast = 8,       // a stayed mast
  kBlocks = 16,    // a city's blocks
  kArches = 32,    // a wall on arches
  kPillars = 64,   // broken pillars
  kSpire = 128,    // a spire
};

inline constexpr int kFaceMoon = -1;    // the Earth's moon
inline constexpr int kFaceLiving = -2;  // seas, land and cloud
inline constexpr int kFaceMolten = -3;  // a dark crust, its cracks alight

struct PaintBall {
  double heading = 0, elevation = 0;
  double radius = 0;  // rad; 0 none
  PaintColour tint;
  // Whose face it wears: a moon kind (render/moons.hpp's moon_kinds), or one of these.
  int face = 0;
};

struct SkyPaint {
  double on = 0;
  PaintColour zenith, horizon, below;
  double horizon_height = 0.25;  // rad: how high the horizon's colour climbs (an e-fold)
  double below_depth = 0.1;      // rad: how soon the colour under the horizon is reached
  double mottle = 0;             // 0 even .. 1: how uneven the backdrop is
  PaintSheet sheets[kPaintSheets];
  PaintLobe lobes[kPaintLobes];
  double stars = 0;  // 0 none .. 1
  // ROCKS: the share of the sky's cells that hold one, the largest's radius (rad), the band of
  // elevations they hang in, their colour and the share of light on their dark side.
  double rocks = 0, rock_size = 0.05, rock_middle = 0.7, rock_band = 0.5;
  PaintColour rock_colour;
  double rock_dark = 0.05;
  PaintBall balls[kPaintBalls];
  // What the rocks, the balls and the ground are lit from.
  double light_heading = 0, light_elevation = 0.2;
  // THE TURN of the stars, the rocks, the balls and the lights: an axis and rad a second.
  double spin_axis[3] = {0, 1, 0};
  double spin = 0;
  // THE LAND: its height (rad; 0 none), 0 round .. 1 crags, its near and far colours; the
  // buildings' height (rad), the share of it built on, their kinds, the share of windows lit; the
  // ground's relief and features; the light that creeps round what stands before a lobe.
  double land = 0, crags = 0;
  PaintColour land_near, land_far;
  double tall = 0, built = 0;
  unsigned buildings = 0;
  double windows = 0;
  double ground_relief = 0.5, ground_cells = 0.6, rim = 0.05;
  double seed = 0;
};

// The painter's uniform block (sky_paint.wgsl's `Paint`), rows of four.
inline constexpr int kPaintRows = 3 + 8 * kPaintSheets + 3 * kPaintLobes + 4 + 2 * kPaintBalls + 5;
// `paint` at `time_s` of the view's clock: the drifts and the turn are worked out here in double,
// so they stay smooth however long the clock has run. `toe`: the view's (FrameView::toe).
// `eye` (world m; null: at the origin): what the sheets with a height shift by.
void paint_rows(const SkyPaint& paint, double time_s, bool toe, float out[kPaintRows][4],
                const double* eye = nullptr);
// THE LIGHT of a painted sky: its mean colour over the upper half (the display's, linear), what a
// map under it can set its lamps and its open ground against.
PaintColour paint_light(const SkyPaint& paint);

struct SkyType;
// The sky types that are painted (render/sky_paints.cpp), a part of `sky_types()`.
std::span<const SkyType> painted_sky_types();

}  // namespace ge::render
