// The painted skies of an earthly war (render/sky_paints_earth.hpp). Colours are a picture's bytes.
//
// ge:summary The painted earthly skies' numbers: night cloud, overcast, summer, burning dusk
// ge:keywords render sky painted-sky moonlit night overcast winter summer dusk glow full-moon halo
// ge:skill render
// ge:test tests/render_sky_paint_test.cpp
#include "render/sky_paints_earth.hpp"

namespace ge::render {

namespace {

constexpr double kDeg = 3.14159265358979 / 180.0;
constexpr double kNear = 150, kFar = 250;  // how high the cloud hangs, m

// A small full moon at `heading`, `elevation` (degrees), `radius` rad across its half, in its glow:
// a bright ring close round it (lobe 0) and a wide faint one (lobe 1), which the sheets that take
// the lobes' light carry on into their cloud.
void full_moon(SkyPaint& p, double heading, double elevation, double radius, double bright,
               const PaintColour& ring, const PaintColour& halo) {
  p.balls[0] = {heading * kDeg,
                elevation * kDeg,
                radius,
                {0.94 * bright, 0.97 * bright, 1.04 * bright},
                kFaceMoon};
  p.lobes[0] = {
      PaintLobeKind::light, heading * kDeg, elevation * kDeg, 2.2 * radius, ring, 1, 0, 0, 1.4};
  p.lobes[1] = {
      PaintLobeKind::light, heading * kDeg, elevation * kDeg, 9 * radius, halo, 1, 0, 0.1, 1.1};
  p.light_heading = (heading + 180) * kDeg;  // behind the eye: the whole face is lit
  p.light_elevation = -elevation * kDeg;
}

}  // namespace

// MOONLIT CLOUD: a deep blue-violet night, thin torn cloud drifting past a small bright moon, few
// stars.
SkyPaint moonlit_cloud() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(13, 14, 34);
  p.horizon = p.below = paint_rgb(38, 40, 74);
  p.horizon_height = 0.35;
  p.stars = 0.2;
  full_moon(p, 60, 34, 0.032, 1.5, {0.3, 0.34, 0.5}, {0.045, 0.05, 0.105});
  PaintSheet& far = p.sheets[0];
  far.strength = 0.85;
  far.dark = paint_rgb(20, 20, 44);
  far.body = paint_rgb(37, 37, 72);
  far.lit = paint_rgb(66, 68, 112);
  far.cover = 0.42;
  far.soft = 0.75;
  far.cells = 2.2;
  far.stretch = 2.4;
  far.heading = 0.5;
  far.curl = 0.12;
  far.billow = 0.3;
  far.relief = 0.25;
  far.fine = 0.55;
  far.flatness = 9;
  far.takes = 0.5;
  far.melt = 0.09;
  far.drift[0] = 0.012;
  far.seed = 91;
  far.height = kFar;
  PaintSheet& near = p.sheets[1];
  near = far;
  near.dark = paint_rgb(26, 26, 54);
  near.body = paint_rgb(48, 49, 88);
  near.lit = paint_rgb(92, 96, 142);
  near.cover = 0.34;
  near.soft = 0.5;
  near.cells = 3.6;
  near.stretch = 1.8;
  near.fine = 0.62;
  near.takes = 0.9;
  near.drift[0] = 0.026;
  near.drift[1] = 0.006;
  near.seed = 92;
  near.height = kNear;
  return p;
}

// SILVER NIGHT: silver-grey cloud racing over dark blue gaps, each cloud bright at its edge.
SkyPaint silver_night() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(7, 12, 27);
  p.horizon = p.below = paint_rgb(44, 53, 72);
  p.horizon_height = 0.3;
  p.stars = 0.25;
  PaintSheet& far = p.sheets[0];
  far.strength = 1;
  far.dark = paint_rgb(24, 32, 50);
  far.body = paint_rgb(38, 47, 65);
  far.lit = paint_rgb(62, 73, 92);
  far.cover = 0.55;
  far.soft = 0.8;
  far.cells = 2;
  far.stretch = 1.7;
  far.heading = 0.9;
  far.curl = 0.1;
  far.billow = 0.4;
  far.relief = 0.3;
  far.flatness = 9;
  far.melt = 0.09;
  far.drift[0] = 0.05;
  far.seed = 93;
  far.height = kFar;
  PaintSheet& near = p.sheets[1];
  near = far;
  near.dark = paint_rgb(150, 162, 181);  // the edge the light comes through
  near.body = paint_rgb(82, 91, 107);
  near.lit = paint_rgb(50, 57, 71);
  near.cover = 0.5;
  near.soft = 0.56;
  near.cells = 2.9;
  near.stretch = 1.5;
  near.billow = 0.55;
  near.relief = 0.55;
  near.fine = 0.6;
  near.pit_rims = 0.75;
  near.drift[0] = 0.13;
  near.drift[1] = 0.02;
  near.seed = 94;
  near.height = kNear;
  return p;
}

// OVERCAST: winter's lid, light grey from side to side, soft darker bands across it, brighter where
// it goes down to the horizon.
SkyPaint overcast() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(150, 155, 162);
  p.horizon = p.below = paint_rgb(196, 199, 202);
  p.horizon_height = 0.3;
  PaintSheet& lid = p.sheets[0];
  lid.strength = 0.9;
  lid.dark = paint_rgb(168, 172, 178);
  lid.body = paint_rgb(153, 158, 165);
  lid.lit = paint_rgb(130, 136, 145);
  lid.cells = 1.5;
  lid.stretch = 2.6;
  lid.heading = 1.1;
  lid.curl = 0.08;
  lid.billow = 0.35;
  lid.relief = 0.15;
  lid.fine = 0.5;
  lid.flatness = 10;
  lid.melt = 0.22;
  lid.drift[0] = 0.012;
  lid.seed = 95;
  lid.height = kFar;
  PaintSheet& bands = p.sheets[1];
  bands = lid;
  bands.strength = 0.8;
  bands.dark = paint_rgb(146, 151, 159);
  bands.body = paint_rgb(126, 132, 142);
  bands.lit = paint_rgb(114, 121, 131);
  bands.cover = 0.45;
  bands.soft = 0.9;
  bands.cells = 2.2;
  bands.stretch = 3.4;
  bands.drift[0] = 0.02;
  bands.seed = 96;
  bands.height = kNear;
  return p;
}

// SUMMER DAY: blue, paler toward the horizon, broken white heaps with grey feet, the sun.
SkyPaint summer_day() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(52, 100, 172);
  p.horizon = p.below = paint_rgb(168, 196, 220);
  p.horizon_height = 0.32;
  p.lobes[0] = {PaintLobeKind::light, 130 * kDeg, 48 * kDeg, 0.024, {9, 8.4, 7}, 1, 0, 0, 2.2};
  p.lobes[1] = {PaintLobeKind::light, 130 * kDeg, 48 * kDeg, 0.24, {0.34, 0.31, 0.24}, 1, 0, 0, 1};
  p.light_heading = 130 * kDeg;
  p.light_elevation = 48 * kDeg;
  PaintSheet& high = p.sheets[0];
  high.strength = 0.5;
  high.dark = paint_rgb(150, 180, 214);
  high.body = paint_rgb(186, 206, 228);
  high.lit = paint_rgb(222, 232, 242);
  high.cover = 0.4;
  high.soft = 0.9;
  high.cells = 1.8;
  high.stretch = 3;
  high.heading = 0.3;
  high.curl = 0.12;
  high.flatness = 9;
  high.melt = 0.12;
  high.drift[0] = 0.006;
  high.seed = 97;
  high.height = kFar;
  PaintSheet& heaps = p.sheets[1];
  heaps = high;
  heaps.strength = 1;
  heaps.dark = paint_rgb(238, 242, 246);  // thin and lit through
  heaps.body = paint_rgb(222, 228, 236);
  heaps.lit = paint_rgb(160, 170, 186);  // a thick one's foot
  heaps.cover = 0.44;
  heaps.soft = 0.3;
  heaps.cells = 2.6;
  heaps.stretch = 1.3;
  heaps.billow = 0.7;
  heaps.relief = 0.3;
  heaps.fine = 0.58;
  heaps.takes = 0.1;
  heaps.drift[0] = 0.014;
  heaps.seed = 98;
  heaps.height = kNear;
  return p;
}

// BURNING DUSK: near-black cloud above, and all round the horizon the orange glow of what burns
// there, on the clouds' undersides too.
SkyPaint burning_dusk() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(34, 9, 7);
  p.horizon = p.below = paint_rgb(238, 98, 22);
  p.horizon_height = 0.24;
  p.mottle = 0.3;
  p.lobes[0] = {
      PaintLobeKind::light, 40 * kDeg, 1 * kDeg, 0.16, {0.6, 0.12, 0.012}, 5, 0, 0.35, 1.4};
  p.lobes[1] = {PaintLobeKind::light, 215 * kDeg, 0, 0.13, {0.5, 0.085, 0.008}, 6, 0, 0.35, 1.4};
  p.light_heading = 40 * kDeg;
  p.light_elevation = 3 * kDeg;
  PaintSheet& smoke = p.sheets[0];
  smoke.strength = 1;
  smoke.dark = paint_rgb(74, 24, 11);
  smoke.body = paint_rgb(38, 16, 12);
  smoke.lit = paint_rgb(18, 10, 10);
  smoke.cover = 0.9;
  smoke.soft = 0.7;
  smoke.cells = 1.7;
  smoke.stretch = 1.8;
  smoke.heading = 0.7;
  smoke.curl = 0.12;
  smoke.billow = 0.45;
  smoke.relief = 0.5;
  smoke.contrast = 1.2;
  smoke.flatness = 10;
  smoke.takes = 0.25;
  smoke.melt = 0.2;
  smoke.drift[0] = 0.01;
  smoke.seed = 101;
  smoke.height = kFar;
  PaintSheet& low = p.sheets[1];
  low = smoke;
  low.dark = paint_rgb(70, 26, 12);
  low.body = paint_rgb(26, 13, 11);
  low.lit = paint_rgb(10, 7, 8);
  low.cover = 0.45;
  low.soft = 0.45;
  low.cells = 2.6;
  low.billow = 0.6;
  low.melt = 0.1;
  low.drift[0] = 0.018;
  low.seed = 102;
  low.height = kNear;
  return p;
}

// LAST LIGHT: grey night cloud, and low on one side the one warm glow the day has left.
SkyPaint last_light() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(26, 29, 38);
  p.horizon = p.below = paint_rgb(58, 60, 70);
  p.horizon_height = 0.28;
  p.lobes[0] = {
      PaintLobeKind::light, 290 * kDeg, 1 * kDeg, 0.1, {0.62, 0.27, 0.08}, 4, 0, 0.2, 1.4};
  p.lobes[1] = {
      PaintLobeKind::light, 290 * kDeg, 2 * kDeg, 0.3, {0.16, 0.075, 0.045}, 2.6, 0, 0.2, 1.3};
  p.light_heading = 290 * kDeg;
  p.light_elevation = 3 * kDeg;
  PaintSheet& high = p.sheets[0];
  high.strength = 0.95;
  high.dark = paint_rgb(60, 63, 74);
  high.body = paint_rgb(44, 47, 57);
  high.lit = paint_rgb(30, 33, 42);
  high.cover = 0.8;
  high.soft = 0.8;
  high.cells = 1.8;
  high.stretch = 2.4;
  high.heading = 1.3;
  high.curl = 0.1;
  high.billow = 0.35;
  high.relief = 0.3;
  high.flatness = 9;
  high.takes = 0.6;
  high.melt = 0.1;
  high.drift[0] = 0.01;
  high.seed = 103;
  high.height = kFar;
  PaintSheet& low = p.sheets[1];
  low = high;
  low.dark = paint_rgb(46, 48, 57);
  low.body = paint_rgb(31, 33, 41);
  low.lit = paint_rgb(20, 22, 29);
  low.cover = 0.4;
  low.soft = 0.5;
  low.cells = 2.8;
  low.stretch = 2.8;
  low.takes = 0.35;
  low.drift[0] = 0.018;
  low.seed = 104;
  low.height = kNear;
  return p;
}

}  // namespace ge::render
