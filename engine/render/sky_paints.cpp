// THE PAINTED SKY TYPES: each a mood and a palette (render/sky_paint.hpp says what each number
// does). Colours are written as a picture's bytes.
//
// ge:summary The painted sky types' catalogue: torn maroon cloud, red blazes, coloured fogs, voids
// ge:keywords render sky painted-sky sky-type catalogue maroon lavender blaze fog murk void
// ge:skill render
// ge:test tests/render_sky_paint_test.cpp
#include <vector>

#include "render/sky_paint.hpp"
#include "render/sky_paints_earth.hpp"
#include "render/sky_style.hpp"

namespace ge::render {

namespace {

constexpr double kDeg = 3.14159265358979 / 180.0;

// How high the sheets hang, m: the one close overhead and the one behind it, and the same under a
// sky with land at its horizon, whose cloud is a landscape's.
constexpr double kNear = 100, kFar = 200, kNearOverLand = 150, kFarOverLand = 250;

// A sponge of cloud close overhead, torn through with pits, sliding over a darker streaked sheet
// that moves half as fast: no light, no horizon, no land.
SkyPaint sponge(const PaintColour far[3], const PaintColour near[3], double pits,
                PaintColour haze) {
  SkyPaint p;
  p.on = 1;
  p.zenith = far[1];
  p.horizon = p.below = haze;
  PaintSheet& back = p.sheets[0];
  back.strength = 1;
  back.dark = far[0];
  back.body = far[1];
  back.lit = far[2];
  back.cells = 9;
  back.stretch = 2.6;
  back.curl = 0.12;
  back.billow = 0.4;
  back.relief = 0.5;
  back.flatness = 2.2;
  back.melt = 0.13;
  back.drift[0] = 0.32;
  back.drift[1] = 0.32;
  back.seed = 1;
  back.height = kFar;
  PaintSheet& front = p.sheets[1];
  front = back;
  front.dark = near[0];
  front.body = near[1];
  front.lit = near[2];
  front.cells = 10;
  front.stretch = 1.4;
  front.billow = 0.7;
  front.relief = 0.7;
  front.pits = pits;
  front.pit_cells = 0.625;
  front.pit_rims = 0.8;
  front.drift[0] = 0.58;
  front.drift[1] = 0.58;
  front.seed = 2;
  front.height = kNear;
  return p;
}

SkyPaint maroon() {
  const PaintColour far[3] = {paint_rgb(6, 3, 2), paint_rgb(20, 11, 10), paint_rgb(40, 23, 23)};
  const PaintColour near[3] = {paint_rgb(30, 15, 17), paint_rgb(58, 30, 36), paint_rgb(92, 58, 70)};
  return sponge(far, near, 0.6, paint_rgb(48, 26, 30));
}

SkyPaint moss() {
  const PaintColour far[3] = {paint_rgb(10, 17, 11), paint_rgb(23, 36, 25), paint_rgb(32, 48, 35)};
  const PaintColour near[3] = {paint_rgb(24, 37, 27), paint_rgb(39, 56, 44), paint_rgb(56, 78, 62)};
  return sponge(far, near, 0.7, paint_rgb(32, 47, 36));
}

// A flat grey-lavender lid with long streaks of haze, and small bright heaps riding under them.
SkyPaint lavender() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(80, 80, 116);
  p.horizon = p.below = paint_rgb(94, 94, 136);
  PaintSheet& haze = p.sheets[0];
  haze.strength = 0.9;
  haze.dark = paint_rgb(88, 88, 126);
  haze.body = paint_rgb(102, 102, 148);
  haze.lit = paint_rgb(120, 120, 176);
  haze.cover = 0.42;
  haze.soft = 0.4;
  haze.cells = 11;
  haze.stretch = 3;
  haze.curl = 0.07;
  haze.billow = 0.3;
  haze.flatness = 2.2;
  haze.melt = 0.13;
  haze.drift[0] = 0.21;
  haze.drift[1] = 0.21;
  haze.seed = 3;
  haze.height = kFar;
  PaintSheet& heaps = p.sheets[1];
  heaps = haze;
  heaps.strength = 1;
  heaps.dark = paint_rgb(102, 102, 150);
  heaps.body = paint_rgb(120, 120, 176);
  heaps.lit = paint_rgb(146, 146, 210);
  heaps.cover = 0.38;
  heaps.soft = 0.5;
  heaps.cells = 16;
  heaps.stretch = 2.2;
  heaps.billow = 0.7;
  heaps.relief = 0.35;
  heaps.drift[0] = 0.48;
  heaps.drift[1] = 0.48;
  heaps.seed = 4;
  heaps.height = kNear;
  return p;
}

// THE BLAZE: an orange ceiling over saturated red bands, a yellow-white fire low on one side whose
// streaks reach a third of the way round, and opposite it a bank of soot that swallows the light.
SkyPaint blaze(double crags, unsigned buildings, double tall, double built, double windows,
               double seed, double land = 0.11, bool black = false) {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(198, 84, 0);
  p.horizon = paint_rgb(206, 26, 0);
  p.below = paint_rgb(30, 12, 6);
  p.horizon_height = 1.1;
  p.mottle = 0.25;
  PaintSheet& bands = p.sheets[0];
  bands.strength = 1;
  bands.dark = paint_rgb(60, 0, 0);
  bands.body = paint_rgb(168, 5, 0);
  bands.lit = paint_rgb(214, 40, 0);
  bands.cover = 0.64;
  bands.soft = 0.9;
  bands.cells = 1.25;
  bands.contrast = 1.5;
  bands.fine = 0.38;
  bands.open = 0.9;
  bands.stretch = 1.9;
  bands.heading = -40 * kDeg;
  bands.curl = 0.08;
  bands.billow = 0.35;
  bands.relief = 0.5;
  bands.flatness = 16;
  bands.takes = 0.35;
  bands.drift[0] = 0.006;
  bands.seed = 5;
  bands.height = kFarOverLand;
  PaintSheet& wisps = p.sheets[1];
  wisps = bands;
  wisps.dark = paint_rgb(8, 0, 0);
  wisps.body = paint_rgb(46, 1, 0);
  wisps.lit = paint_rgb(120, 6, 0);
  wisps.cover = 0.42;
  wisps.soft = 0.6;
  wisps.cells = 1.9;
  wisps.stretch = 2.2;
  wisps.takes = 0.02;
  wisps.drift[0] = 0.01;
  wisps.seed = 6;
  wisps.height = kNearOverLand;
  PaintSheet& soot = p.sheets[2];
  soot = wisps;
  soot.dark = paint_rgb(0, 0, 0);
  soot.body = paint_rgb(3, 0, 0);
  soot.lit = paint_rgb(26, 2, 0);
  soot.cover = 0.02;
  soot.soft = 0.5;
  soot.billow = 0.7;
  soot.takes = 0;
  soot.flatness = 4;
  soot.stretch = 1.6;
  soot.seed = 7;
  p.lobes[0] = {
      PaintLobeKind::light, 196 * kDeg, 19 * kDeg, 0.1, {8, 2.9, 0.02}, 4, 0.2, 0.12, 1.5};
  p.lobes[1] = {PaintLobeKind::light, 198 * kDeg, 22 * kDeg, 0.055, {8, 8, 3}, 3.2, 0, 0.2, 1.7};
  p.lobes[2] = {PaintLobeKind::smoke, 2 * kDeg, 20 * kDeg, 0.42, {}, 1.5, 0, 0.55, 3};
  p.lobes[3] = {PaintLobeKind::smoke, 308 * kDeg, 17 * kDeg, 0.17, {}, 2.4, 0, 0.8, 3};
  p.lobes[4] = {
      PaintLobeKind::light, 92 * kDeg, 5 * kDeg, 0.1, {0.95, 0.34, 0.004}, 6, 0, 0.35, 1.6};
  p.light_heading = 194 * kDeg;
  p.light_elevation = 20 * kDeg;
  p.land = land;
  p.crags = crags;
  p.buildings = buildings;
  p.tall = tall;
  p.built = built;
  p.windows = windows;
  p.land_near = black ? paint_rgb(20, 15, 16) : paint_rgb(36, 23, 17);
  p.land_far = black ? paint_rgb(9, 8, 12) : paint_rgb(48, 27, 18);
  p.ground_relief = 0.6;
  p.seed = seed;
  return p;
}

// THE FOGS: two great soft clouds of light, each its own colour, sliding over each other in the
// dark; where they cross they add up. No edge, no horizon, no light but their own.
struct Fog {
  PaintColour dark, body, lit;
  double cells, stretch, drift[2];
};
SkyPaint fogs(const Fog& far, const Fog& near, double billow, double melt) {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = {0, 0, 0};
  for (int k = 0; k < 2; ++k) {
    const Fog& f = k == 0 ? far : near;
    PaintSheet& s = p.sheets[k];
    s.strength = 1;
    s.add = true;
    s.dark = f.dark;
    s.body = f.body;
    s.lit = f.lit;
    s.cells = f.cells;
    s.stretch = f.stretch;
    s.curl = 0.03;
    s.heading = k == 0 ? 0.5 : -0.9;
    s.contrast = 1.3;
    s.fine = 0.44;
    s.billow = billow;
    s.relief = 0.2;
    s.flatness = 9;
    s.melt = melt;
    s.drift[0] = f.drift[0];
    s.drift[1] = f.drift[1];
    s.seed = 11 + k;
    s.height = k == 0 ? kFar : kNear;
  }
  p.horizon = p.below = {0.8 * (far.body.r + near.body.r), 0.8 * (far.body.g + near.body.g),
                         0.8 * (far.body.b + near.body.b)};
  return p;
}

SkyPaint murk() {
  return fogs(
      {paint_rgb(2, 1, 0), paint_rgb(46, 20, 5), paint_rgb(152, 80, 18), 1.4, 1.2, {0.5, 0.5}},
      {paint_rgb(0, 2, 2), paint_rgb(9, 24, 27), paint_rgb(54, 98, 106), 1.7, 1.2, {0.16, 0.16}},
      0.2, 0.06);
}

SkyPaint gold() {
  return fogs(
      {paint_rgb(0, 0, 0), paint_rgb(48, 22, 2), paint_rgb(255, 158, 44), 1.4, 1.15, {0.62, 0.62}},
      {paint_rgb(0, 0, 0), paint_rgb(46, 31, 13), paint_rgb(255, 220, 128), 1.4, 1.2, {0.2, 0.2}},
      0.25, 0.06);
}

SkyPaint blood() {
  return fogs(
      {paint_rgb(6, 0, 0), paint_rgb(48, 1, 0), paint_rgb(128, 4, 0), 1.4, 1.2, {0.5, 0.95}},
      {paint_rgb(0, 0, 0), paint_rgb(12, 1, 0), paint_rgb(170, 36, 6), 2, 1.3, {0.6, 0.6}}, 0.25,
      0.06);
}

// EMBERS: small orange billows all over, dark between them, a small pale sun in the cloud, and a
// jagged brown range in the mist.
SkyPaint embers(bool near) {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(130, 44, 0);
  p.horizon = near ? paint_rgb(150, 24, 0) : paint_rgb(204, 24, 0);
  p.below = paint_rgb(40, 18, 10);
  p.horizon_height = 0.6;
  PaintSheet& billows = p.sheets[0];
  billows.strength = 1;
  billows.dark = paint_rgb(26, 5, 0);
  billows.body = near ? paint_rgb(124, 32, 0) : paint_rgb(150, 18, 0);
  billows.lit = paint_rgb(240, 122, 8);
  billows.cover = 0.82;
  billows.soft = 0.8;
  billows.cells = 3.8;
  billows.stretch = 1.5;
  billows.heading = 1.6;
  billows.curl = 0.04;
  billows.billow = 0.45;
  billows.relief = 0.7;
  billows.contrast = 1.35;
  billows.fine = 0.6;
  billows.flatness = 18;
  billows.melt = near ? 0.12 : 0.36;
  billows.takes = 0.6;
  billows.drift[0] = 0.02;
  billows.seed = 21;
  billows.height = kNearOverLand;
  p.lobes[0] = {PaintLobeKind::light, 17 * kDeg, 36 * kDeg, 0.05, {1.6, 1.0, 0.8}, 1, 0, 0, 3};
  p.lobes[1] = {
      PaintLobeKind::light, 17 * kDeg, 36 * kDeg, 0.3, {0.35, 0.1, 0.01}, 1.4, 0, 0.3, 1.5};
  p.light_heading = 17 * kDeg;
  p.light_elevation = 36 * kDeg;
  p.land = near ? 0.4 : 0.26;
  p.crags = 1;
  p.land_near = near ? paint_rgb(30, 21, 10) : paint_rgb(62, 30, 12);
  p.land_far = near ? paint_rgb(46, 30, 13) : paint_rgb(74, 20, 6);
  p.buildings = kSpire | kMast | kBlocks;
  p.tall = 0.3;
  p.built = near ? 0.4 : 0;
  p.seed = 3;
  return p;
}

// THE MAW: red-brown swirls round a black hole overhead with stars and rocks in it, a white blaze
// high on one side, grey ground and broken pillars.
SkyPaint maw() {
  SkyPaint p;
  p.on = 1;
  p.zenith = paint_rgb(4, 1, 1);
  p.horizon = paint_rgb(48, 11, 2);
  p.below = paint_rgb(30, 24, 20);
  p.horizon_height = 0.3;
  p.stars = 0.8;
  PaintSheet& swirl = p.sheets[0];
  swirl.strength = 1;
  swirl.dark = paint_rgb(15, 4, 1);
  swirl.body = paint_rgb(62, 13, 3);
  swirl.lit = paint_rgb(120, 27, 13);
  swirl.cover = 0.92;
  swirl.soft = 0.8;
  swirl.cells = 1.8;
  swirl.stretch = 1.2;
  swirl.heading = 0.6;
  swirl.curl = 0.3;
  swirl.billow = 0.4;
  swirl.relief = 0.6;
  swirl.contrast = 1.4;
  swirl.flatness = 9;
  swirl.melt = 0.22;
  swirl.takes = 0.3;
  swirl.open = 1;
  swirl.drift[0] = 0.006;
  swirl.seed = 31;
  swirl.height = kNearOverLand;
  p.lobes[0] = {
      PaintLobeKind::light, 225 * kDeg, 33 * kDeg, 0.17, {9, 3.2, 0.12}, 1.5, 0, 0.8, 1.9};
  p.lobes[1] = {
      PaintLobeKind::light, 225 * kDeg, 33 * kDeg, 0.36, {0.3, 0.05, 0.01}, 1.6, 0, 0.6, 2};
  p.rocks = 0.9;
  p.rock_size = 0.05;
  p.rock_middle = 1.35;
  p.rock_band = 0.35;
  p.rock_colour = paint_rgb(130, 90, 70);
  p.light_heading = 220 * kDeg;
  p.light_elevation = 30 * kDeg;
  p.land = 0.09;
  p.crags = 0.25;
  p.land_near = paint_rgb(66, 67, 70);
  p.land_far = paint_rgb(26, 21, 20);
  p.buildings = kPillars | kBlocks;
  p.tall = 0.26;
  p.built = 0.45;
  p.seed = 4;
  return p;
}

// AIRLESS: stars to the ground, a pale teal glow behind a black range.
SkyPaint airless() {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.below = {0, 0, 0};
  p.horizon = paint_rgb(34, 66, 66);
  p.horizon_height = 0.1;
  p.stars = 1;
  p.lobes[0] = {
      PaintLobeKind::light, 7 * kDeg, 3 * kDeg, 0.26, {0.22, 0.42, 0.40}, 1.7, 0, 0.1, 1.7};
  p.light_heading = 7 * kDeg;
  p.light_elevation = 12 * kDeg;
  p.land = 0.16;
  p.crags = 1;
  p.land_near = paint_rgb(48, 51, 52);
  p.land_far = paint_rgb(38, 52, 54);
  p.buildings = kSpire | kDome;
  p.tall = 0.12;
  p.built = 0.2;
  p.ground_relief = 1;
  p.seed = 6;
  return p;
}

// ASTEROIDS: black space with a red cloud on one side and a violet one on the other, a cratered
// moon, rocks lit from the side, all of it turning.
SkyPaint asteroids(double turn, double axis_x, double axis_y, double axis_z) {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = {0, 0, 0};
  p.stars = 1;
  p.lobes[0] = {
      PaintLobeKind::light, 50 * kDeg, 2 * kDeg, 0.5, {0.13, 0.006, 0.001}, 1.5, 0, 0.9, 2};
  p.lobes[1] = {PaintLobeKind::light, 235 * kDeg, 0, 0.36, {0.006, 0.0015, 0.055}, 2, 0, 0.9, 2};
  p.lobes[2] = {
      PaintLobeKind::light, 312 * kDeg, -8 * kDeg, 0.16, {0.015, 0.007, 0.13}, 1.4, 0, 0.8, 1.6};
  p.balls[0] = {8 * kDeg, 2 * kDeg, 0.5, {0.62, 0.33, 0.25}, 5};
  p.rocks = 0.9;
  p.rock_size = 0.3;
  p.rock_middle = 0;
  p.rock_band = 1.2;
  p.rock_colour = paint_rgb(148, 126, 114);
  p.rock_dark = 0.07;
  p.light_heading = 285 * kDeg;
  p.light_elevation = 25 * kDeg;
  p.spin = turn * kDeg;
  p.spin_axis[0] = axis_x;
  p.spin_axis[1] = axis_y;
  p.spin_axis[2] = axis_z;
  return p;
}

// WISPS: stars, torn veils of pink and red gas, a small red planet.
SkyPaint wisps() {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = {0, 0, 0};
  p.stars = 1;
  PaintSheet& veil = p.sheets[0];
  veil.strength = 1;
  veil.add = true;
  veil.dark = {0, 0, 0};
  veil.body = paint_rgb(34, 4, 10);
  veil.lit = paint_rgb(190, 70, 90);
  veil.cells = 1.6;
  veil.curl = 0.3;
  veil.billow = 0.2;
  veil.contrast = 1.5;
  veil.flatness = 1;
  veil.melt = 0.05;
  veil.seed = 41;
  p.balls[0] = {200 * kDeg, 24 * kDeg, 0.07, {1.0, 0.3, 0.2}, 2};
  p.light_heading = 140 * kDeg;
  p.light_elevation = 30 * kDeg;
  return p;
}

// THE STORM: grey sheets, violet light through their torn holes with a blue-green edge, both
// sheets crawling opposite ways.
SkyPaint storm(PaintColour through, PaintColour edge) {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = paint_rgb(92, 98, 122);
  PaintSheet& grey = p.sheets[0];
  grey.strength = 1;
  grey.dark = paint_rgb(40, 44, 46);
  grey.body = paint_rgb(88, 96, 99);
  grey.lit = paint_rgb(184, 200, 212);
  grey.cells = 2.6;
  grey.curl = 0.04;
  grey.billow = 0.4;
  grey.relief = 0.3;
  grey.contrast = 1.25;
  grey.fine = 0.42;
  grey.flatness = 10;
  grey.melt = 0.05;
  grey.drift[0] = 0.14;
  grey.drift[1] = 0.15;
  grey.seed = 51;
  grey.height = kNear;
  PaintSheet& light = p.sheets[1];
  light = grey;
  light.dark = edge;
  light.body = through;
  light.lit = {1.25 * through.r, 1.25 * through.g, 1.15 * through.b};
  light.cover = 0.48;
  light.soft = 0.42;
  light.cells = 3.4;
  light.curl = 0.05;
  light.relief = 0.15;
  light.contrast = 1.05;
  light.fine = 0.42;
  light.pit_rims = 0.9;
  light.drift[0] = -0.16;
  light.drift[1] = -0.18;
  light.seed = 52;
  light.height = kFar;
  return p;
}

// NOTHING: black, with stars or without.
SkyPaint nothing(double stars, bool moon) {
  SkyPaint p;
  p.on = 1;
  p.stars = stars;
  if (moon) p.balls[0] = {118 * kDeg, 62 * kDeg, 0.21, {0.6, 0.6, 0.62}, kFaceMoon};
  p.light_heading = 298 * kDeg;  // behind the eye: a full moon
  p.light_elevation = -58 * kDeg;
  return p;
}

// THE LID: one low even sheet of fine streaks, near dark, that never opens.
SkyPaint lid(PaintColour thin, PaintColour body, PaintColour lit, double speed) {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = body;
  PaintSheet& s = p.sheets[0];
  s.strength = 1;
  s.dark = thin;
  s.body = body;
  s.lit = lit;
  s.cells = 7;
  s.stretch = 2.4;
  s.heading = 1.75;
  s.curl = 0.03;
  s.billow = 0.4;
  s.relief = 0.25;
  s.contrast = 1.2;
  s.fine = 0.6;
  s.flatness = 9;
  s.melt = 0.05;
  s.drift[0] = speed;
  s.drift[1] = 0.6 * speed;
  s.seed = 61;
  s.height = kFar;
  PaintSheet& over = p.sheets[1];
  over = s;
  over.strength = 0.5;
  over.cells = 3;
  over.cover = 0.6;
  over.soft = 0.9;
  over.drift[0] = 0.4 * speed;
  over.seed = 62;
  over.height = kNear;
  return p;
}

// THE FURNACE WORLDS: a rust-brown cloud of gas across black space, two molten planets with fire at
// their edges, rocks between them.
SkyPaint furnaces() {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = {0, 0, 0};
  p.stars = 0.7;
  PaintSheet& gas = p.sheets[0];
  gas.strength = 1;
  gas.add = true;
  gas.dark = {0, 0, 0};
  gas.body = paint_rgb(34, 17, 9);
  gas.lit = paint_rgb(112, 62, 42);
  gas.cells = 1.5;
  gas.curl = 0.1;
  gas.billow = 0.35;
  gas.contrast = 1.15;
  gas.flatness = 1;
  gas.melt = 0.05;
  gas.seed = 74;
  p.lobes[0] = {PaintLobeKind::gap, 180 * kDeg, 5 * kDeg, 0.75, {}, 1.2, 0, 0.6, 3};
  p.lobes[1] = {
      PaintLobeKind::light, 338 * kDeg, 24 * kDeg, 0.352, {1.1, 0.07, 0.01}, 1, 0, 0.05, 14};
  p.lobes[2] = {
      PaintLobeKind::light, 300 * kDeg, 14 * kDeg, 0.143, {1.2, 0.09, 0.01}, 1, 0, 0.05, 10};
  p.balls[0] = {338 * kDeg, 24 * kDeg, 0.33, {1.5, 0.95, 0.7}, kFaceMolten};
  p.balls[1] = {300 * kDeg, 14 * kDeg, 0.13, {2.2, 1.6, 1.2}, kFaceMolten};
  p.rocks = 0.35;
  p.rock_size = 0.12;
  p.rock_middle = 0.5;
  p.rock_band = 0.5;
  p.rock_colour = paint_rgb(190, 150, 120);
  p.light_heading = 110 * kDeg;
  p.light_elevation = 20 * kDeg;
  p.seed = 9;
  return p;
}

// ORBIT: a living world filling the sky overhead, a violet cloud with stars being born in it.
SkyPaint orbit() {
  SkyPaint p;
  p.on = 1;
  p.zenith = p.horizon = p.below = {0, 0, 0};
  p.stars = 0.8;
  PaintSheet& gas = p.sheets[2];  // only where the smoke gathers
  gas.strength = 1;
  gas.add = true;
  gas.dark = paint_rgb(10, 4, 24);
  gas.body = paint_rgb(44, 28, 90);
  gas.lit = paint_rgb(150, 124, 190);
  gas.cover = 0;
  gas.soft = 0.7;
  gas.cells = 5;
  gas.billow = 0.8;
  gas.curl = 0.1;
  gas.flatness = 1;
  gas.seed = 82;
  p.lobes[0] = {PaintLobeKind::smoke, 350 * kDeg, 12 * kDeg, 0.42, {}, 0.9, 0, 0.7, 2.4};
  p.lobes[1] = {PaintLobeKind::light, 358 * kDeg, 22 * kDeg, 0.03, {0.8, 0.75, 1}, 1, 0, 0.6, 1.4};
  p.lobes[2] = {PaintLobeKind::light, 346 * kDeg, 3 * kDeg, 0.02, {0.8, 0.6, 1}, 1, 0, 0.6, 1.4};
  p.lobes[3] = {
      PaintLobeKind::light, 25 * kDeg, 60 * kDeg, 0.12, {1.5, 0.45, 0.2}, 1, 0.25, 0.2, 1.3};
  p.balls[0] = {118 * kDeg, 66 * kDeg, 0.62, {0.85, 0.85, 0.88}, kFaceLiving};
  p.light_heading = 335 * kDeg;
  p.light_elevation = -20 * kDeg;
  return p;
}

SkyType type(std::string_view name, std::string_view caption, const SkyPaint& paint) {
  SkyType t;
  t.name = name;
  t.caption = caption;
  t.style.paint = paint;
  t.style.floating = 1;
  t.moons = "none";
  return t;
}

}  // namespace

std::span<const SkyType> painted_sky_types() {
  static const std::vector<SkyType> types = {
      type("maroon", "Two torn sheets of dull maroon cloud close overhead, over near black",
           maroon()),
      type("lavender", "Two grey-lavender sheets, the near one in bright puffs", lavender()),
      type("moss", "Two torn sheets of dark green", moss()),
      type("blaze",
           "An orange ceiling, a white fire low on one side, soot opposite, a base in the dunes",
           blaze(0.1, kDome | kBlocks, 0.07, 0.4, 0.05, 1)),
      type("blaze-walls", "The blaze over walls, gates on arches and domes",
           blaze(0.2, kArches | kDome, 0.38, 0.75, 0.01, 2)),
      type("blaze-cliffs", "The blaze behind black cliffs", blaze(0.75, 0, 0, 0, 0, 3, 0.42, true)),
      type("blaze-stacks", "The blaze over ridges and rows of stacks",
           blaze(0.6, kStacks | kMast, 0.4, 0.34, 0.03, 4, 0.18, true)),
      type("blaze-towers", "The blaze behind giant bulb-headed towers and masts",
           blaze(0.15, kBulbTower | kMast, 0.45, 0.5, 0.02, 5, 0.11, true)),
      type("blaze-city", "The blaze over a city, its windows lit",
           blaze(0.2, kBlocks | kSpire | kMast, 0.42, 0.95, 0.17, 6)),
      type("embers", "Small orange billows, a pale sun in them, jagged mountains in the mist",
           embers(true)),
      type("cinders", "The same billows over a red horizon and low red crags", embers(false)),
      type("maw", "Red-brown swirls round a black hole overhead, a white blaze high on one side",
           maw()),
      type("airless", "Stars to the ground and a teal glow behind black mountains", airless()),
      type("asteroids",
           "A cratered moon and side-lit rocks between a red and a violet cloud, turning",
           asteroids(2, 0, 1, 1)),
      type("wisps", "Stars, torn veils of pink gas and a small red planet", wisps()),
      type("murk", "Rust and teal fog sliding over each other in the dark", murk()),
      type("gold", "Smoky gold, lit from behind and rolling", gold()),
      type("blood", "Deep red smoke with embers in it, going to black", blood()),
      type("storm", "Grey cloud torn over violet light",
           storm(paint_rgb(136, 122, 214), paint_rgb(44, 82, 108))),
      type("dusk", "A low dark lid of brown streaks",
           lid(paint_rgb(20, 16, 15), paint_rgb(42, 34, 31), paint_rgb(72, 60, 54), 0.1)),
      type("slate", "A low dark lid of blue-grey streaks, racing",
           lid(paint_rgb(14, 18, 19), paint_rgb(33, 40, 42), paint_rgb(58, 69, 74), 0.42)),
      type("pitch", "A lid so dark that it only just shows",
           lid(paint_rgb(9, 7, 7), paint_rgb(20, 18, 17), paint_rgb(38, 32, 29), 0.095)),
      type("furnaces", "Molten planets ringed with fire in a cloud of rust", furnaces()),
      type("orbit", "A living world overhead and a violet cloud of young stars", orbit()),
      type("black", "Nothing at all: black", nothing(0, false)),
      type("starfield", "Stars alone", nothing(1, false)),
      type("moonlight", "Stars and a great full moon overhead", nothing(0.4, true)),
      type("moonlit-cloud",
           "Thin torn cloud drifting past a small bright moon, a blue-violet night",
           moonlit_cloud()),
      type("silver-night", "Silver-grey cloud with bright edges racing over dark blue gaps",
           silver_night()),
      type("overcast", "Winter's light grey lid, soft darker bands, brighter low down", overcast()),
      type("summer-day", "Blue with broken white cloud and the sun", summer_day()),
      type("burning-dusk", "Near-black cloud over an orange glow all round the horizon",
           burning_dusk()),
      type("last-light", "Grey night cloud with one low warm glow on one side", last_light()),
  };
  return types;
}

}  // namespace ge::render
