// The painted sky's numbers into its uniform block, and its mean light (render/sky_paint.hpp).
//
// ge:summary The painted sky's rows for the GPU, its drift, turn and shift, its mean light
// ge:keywords render sky painted-sky sky-paint paint_rows paint_light paint_rgb drift spin parallax
// ge:skill render
// ge:test tests/render_sky_paint_test.cpp
#include "render/sky_paint.hpp"

#include <algorithm>
#include <cmath>

#include "render/view.hpp"

namespace ge::render {

namespace {

double linear(double byte) {
  const double c = std::clamp(byte / 255.0, 0.0, 1.0);
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

// `x` within a tile, 0..1.
double wrapped(double x) { return x - std::floor(x); }

PaintColour mix(const PaintColour& a, const PaintColour& b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

}  // namespace

PaintColour paint_rgb(double r, double g, double b) { return {linear(r), linear(g), linear(b)}; }

void paint_rows(const SkyPaint& p, double time_s, bool toe, float out[kPaintRows][4],
                const double* eye) {
  int at = 0;
  const auto row = [&](double a, double b, double c, double d) {
    out[at][0] = static_cast<float>(a);
    out[at][1] = static_cast<float>(b);
    out[at][2] = static_cast<float>(c);
    out[at][3] = static_cast<float>(d);
    ++at;
  };
  const auto colour = [&](const PaintColour& c, double w) { row(c.r, c.g, c.b, w); };
  const auto toward = [&](double heading, double elevation, double w) {
    double d[3];
    look_dir(heading, elevation, d);
    row(d[0], d[1], d[2], w);
  };
  colour(p.zenith, p.horizon_height);
  colour(p.horizon, p.mottle);
  colour(p.below, p.below_depth);
  for (const PaintSheet& s : p.sheets) {
    colour(s.dark, s.cover);
    colour(s.body, s.soft);
    colour(s.lit, s.add ? 1 : 0);
    row(s.cells, std::max(s.stretch, 0.1), s.curl, s.billow);
    row(s.relief, s.flatness, s.takes, s.strength);
    // The noise's tile is eight features across, and its coarsest read is a sixteenth of a
    // feature's frequency: a drift of 16 tiles brings every read back to where it was.
    const double period = 16 * 8;
    // Where the eye stands under it, in its features along and across its heading.
    double under[2] = {0, 0};
    if (eye && s.height > 0) {
      const double x = eye[0] / s.height * s.cells, z = eye[2] / s.height * s.cells;
      const double c = std::cos(s.heading), n = std::sin(s.heading);
      under[0] = (x * c + z * n) / std::max(s.stretch, 0.1);
      under[1] = z * c - x * n;
    }
    row(16 * wrapped((s.drift[0] * time_s + under[0]) / period + 0.37 * s.seed),
        16 * wrapped((s.drift[1] * time_s + under[1]) / period + 0.61 * s.seed),
        wrapped(s.change * time_s + 0.173 * s.seed), s.heading);
    row(s.pits, std::max(s.pit_cells, 0.125), s.pit_rims, s.melt);
    row(s.contrast, s.fine, s.open, s.height);
  }
  for (const PaintLobe& l : p.lobes) {
    toward(l.heading, l.elevation, std::max(l.radius, 1e-3));
    colour(l.colour, static_cast<double>(l.kind));
    row(std::max(l.wide, 0.1), l.rays, l.torn, l.hard);
  }
  row(p.rocks, p.rock_size, p.rock_middle, p.rock_band);
  colour(p.rock_colour, p.rock_dark);
  toward(p.light_heading, p.light_elevation, p.stars);
  const double length = std::max(std::hypot(p.spin_axis[0], p.spin_axis[1], p.spin_axis[2]), 1e-9);
  const double half = 0.5 * std::fmod(p.spin * time_s, 2 * 3.14159265358979);
  const double s = std::sin(half) / length;
  row(p.spin_axis[0] * s, p.spin_axis[1] * s, p.spin_axis[2] * s, std::cos(half));
  for (const PaintBall& b : p.balls) {
    toward(b.heading, b.elevation, b.radius);
    colour(b.tint, b.face);
  }
  row(p.land, p.crags, p.tall, p.built);
  colour(p.land_near, p.buildings);
  colour(p.land_far, p.windows);
  row(p.ground_relief, p.ground_cells, p.rim, p.seed);
  row(toe ? 1 : 0, 0, 0, 0);
}

PaintColour paint_light(const SkyPaint& p) {
  // The backdrop's mean over the upper half by solid angle, each lobe's light over what it spans,
  // then each sheet's body over them by its cover.
  double low = 0;
  constexpr int kSteps = 32;
  for (int i = 0; i < kSteps; ++i) {
    const double el = std::asin((i + 0.5) / kSteps);
    low += std::exp(-el / std::max(p.horizon_height, 1e-3)) / kSteps;
  }
  PaintColour c = mix(p.zenith, p.horizon, low);
  PaintColour lobes;
  for (const PaintLobe& l : p.lobes) {
    if (l.kind != PaintLobeKind::light) continue;
    // The share of the half sphere inside a third of its strength, a low one half under the
    // horizon.
    const double share = std::min(0.5 * l.radius * l.radius * l.wide, 1.0) *
                         std::clamp(0.5 + l.elevation / std::max(l.radius, 1e-3), 0.0, 1.0);
    lobes.r += l.colour.r * share;
    lobes.g += l.colour.g * share;
    lobes.b += l.colour.b * share;
  }
  c = {c.r + lobes.r, c.g + lobes.g, c.b + lobes.b};
  for (const PaintSheet& s : p.sheets) {
    if (s.strength <= 0) continue;
    const double cover = std::clamp(s.cover, 0.0, 1.0) * s.strength * (1 - 0.4 * s.pits);
    // A fog of light runs evenly from its dark to its lit: their shares over the noise's spread.
    const PaintColour mean = s.add ? PaintColour{0.5 * s.dark.r + 0.2 * s.body.r + 0.15 * s.lit.r,
                                                 0.5 * s.dark.g + 0.2 * s.body.g + 0.15 * s.lit.g,
                                                 0.5 * s.dark.b + 0.2 * s.body.b + 0.15 * s.lit.b}
                                   : s.body;
    const PaintColour own = {mean.r + 0.6 * s.takes * lobes.r, mean.g + 0.6 * s.takes * lobes.g,
                             mean.b + 0.6 * s.takes * lobes.b};
    if (s.add) {
      c = {c.r + own.r * cover, c.g + own.g * cover, c.b + own.b * cover};
    } else {
      c = mix(c, own, cover);
    }
  }
  for (const PaintBall& b : p.balls) {
    // A ball by the share of the half sphere it fills, its face a quarter as bright as its tint.
    const double share = b.elevation > -b.radius ? 0.25 * 0.5 * b.radius * b.radius : 0;
    c = {c.r + b.tint.r * share, c.g + b.tint.g * share, c.b + b.tint.b * share};
  }
  return c;
}

}  // namespace ge::render
