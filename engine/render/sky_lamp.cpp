// The drawn sky's light by its pieces (render/sky_lamp.hpp): the air by a short march, the clouds
// by their columns, the painted sky by its parts' means.
//
// ge:summary Defines update_sky_lamp: the air's march, the beam, the clouds, the painted parts
// ge:keywords render sky-lamp update_sky_lamp single-scattering optical-depth aureole von-mises
// ge:keywords fisher exposure painted-sky
// ge:skill render
// ge:test tests/render_sky_lamp_test.cpp
#include "render/sky_lamp.hpp"

#include <algorithm>
#include <cmath>

#include "render/clouds.hpp"
#include "render/night.hpp"

namespace ge::render {

namespace {

using Rgb = std::array<double, 3>;
using Pieces = std::array<Rgb, bake::kDomePieces>;

constexpr double kPi = 3.14159265358979323846;
constexpr int kUpper = bake::kDomeUnder;  // the pieces over the horizon come first

// render/wgsl/atmosphere.wgsl's air.
constexpr double kGround = 6360, kTop = 6460;  // km
constexpr Rgb kRayleigh = {5.904e-3, 12.338e-3, 28.215e-3}, kOzone = {2.597e-3, 1.598e-3, 0};
constexpr double kMie = 3.996e-3, kMieAbsorbs = 4.40e-3, kRayleighKm = 8, kOzoneKm = 25,
                 kOzoneHalf = 15;
constexpr double kAgain = 0.9;  // light scattered more than once, against once and evenly
constexpr double kGroundGives = 0.3;

// render/wgsl/frame.wgsl's eye.
constexpr double kWhiteKey = 0.78, kDeckKey = 0.6, kAdaptLux = 14, kAdaptGain = 0.6,
                 kBrightSide = 3.2;
constexpr double kBrightest = 1.5;  // of the display's white: no drawn sky is lit past it
constexpr double kMostBeam = 2;     // nor a face turned to the sun, however dark the ground is

constexpr double kSunWide = 0.3;    // rad: how wide its straight light is laid
constexpr double kStep = 0.0035;    // rad: the lamp gone less than this, the air is as it was
constexpr int kCloudWays = 8;       // asked a frame
constexpr double kSideways = 0.11;  // of a cloud's depth, what turns light back: droplets throw
                                    // nearly all of it ahead

double lum(const Rgb& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

// The ways looked along in each piece (unit, y up), each filling an even share of it.
const std::array<Rgb, size_t{bake::kDomePieces} * kSkyLampWays>& ways() {
  static const auto table = [] {
    std::array<Rgb, size_t{bake::kDomePieces} * kSkyLampWays> out{};
    for (int p = 0; p < bake::kDomePieces; p++) {
      for (int w = 0; w < kSkyLampWays; w++) {
        double foot = -1, top = 0, turn = (w + 0.5) / kSkyLampWays, wide = 2 * kPi;
        const int ring = p / bake::kDomeAround;
        if (p == bake::kDomeUnder - 1) {
          foot = bake::kDomeSines[bake::kDomeRings];
          top = 1;
        } else if (p != bake::kDomeUnder) {
          foot = bake::kDomeSines[ring];
          top = bake::kDomeSines[ring + 1];
          wide = kPi / 3;
          turn = p % bake::kDomeAround - 0.5 + ((w & 1) + 0.5) / 2;
        }
        const double y = foot + (top - foot) * ((w >> 1) + 0.5) / 2;
        const double flat = std::sqrt(1 - y * y), a = turn * wide;
        out[static_cast<size_t>(p) * kSkyLampWays + static_cast<size_t>(w)] = {
            flat * std::cos(a), y, flat * std::sin(a)};
      }
    }
    return out;
  }();
  return table;
}

// How far from `r` km out along a way of cosine `mu` to the zenith the shell of `radius` is; -1:
// it is not met ahead.
double to_shell(double r, double mu, double radius) {
  const double b = r * mu, disc = b * b - r * r + radius * radius;
  if (disc < 0) return -1;
  const double s = std::sqrt(disc);
  return -b - s >= 0 ? -b - s : (-b + s >= 0 ? -b + s : -1);
}

struct Medium {
  Rgb rayleigh, extinction;
  double dust;
};
Medium medium(const SkyStyle& s, double km) {
  const double h = std::max(km, 0.0), thin = std::exp(-h / kRayleighKm),
               low = std::exp(-h / std::max(s.dust_height, 0.05)),
               ozone = std::max(0.0, 1 - std::fabs(h - kOzoneKm) / kOzoneHalf);
  Medium m;
  m.dust = kMie * s.dust * low;
  for (size_t k = 0; k < 3; k++) {
    m.rayleigh[k] = kRayleigh[k] * s.rayleigh[k] * thin;
    m.extinction[k] = m.rayleigh[k] + m.dust + kMieAbsorbs * s.dust * s.dust_absorb[k] * low +
                      kOzone[k] * s.ozone * ozone;
  }
  return m;
}

// What the air lets by from `r` km out to its top along a way of cosine `mu`; none through the
// ground.
Rgb let_by(const SkyStyle& s, double r, double mu) {
  if (mu < 0 && to_shell(r, mu, kGround) > 0) return {0, 0, 0};
  constexpr int kSteps = 10;
  const double far = to_shell(r, mu, kTop);
  Rgb depth{};
  for (int i = 0; i < kSteps; i++) {  // the steps grow outward: the air is thick near the ground
    const double a = double{1.0} * i / kSteps, b = double{1.0} * (i + 1) / kSteps;
    const double t = far * (a * a + b * b) / 2, dt = far * (b * b - a * a);
    const Medium m = medium(s, std::sqrt(r * r + t * t + 2 * r * mu * t) - kGround);
    for (size_t k = 0; k < 3; k++) depth[k] += m.extinction[k] * dt;
  }
  return {std::exp(-depth[0]), std::exp(-depth[1]), std::exp(-depth[2])};
}

// The air's light along `d` from a lamp toward `to`, per unit of its light outside the air.
Rgb air_along(const SkyStyle& s, double r, const Rgb& d, const Rgb& to) {
  constexpr int kSteps = 12;
  const double c = d[0] * to[0] + d[1] * to[1] + d[2] * to[2], g = s.dust_g,
               rayleigh = 3 / (16 * kPi) * (1 + c * c),
               thin = std::max(1 + g * g - 2 * g * c, 1e-4),
               dust = 3 / (8 * kPi) * ((1 - g * g) * (1 + c * c)) /
                      ((2 + g * g) * thin * std::sqrt(thin)),
               even = kAgain / (4 * kPi);
  const double ground = d[1] < 0 ? to_shell(r, d[1], kGround) : -1;
  const double far = ground > 0 ? ground : to_shell(r, d[1], kTop);
  Rgb sum{}, depth{};
  for (int i = 0; i < kSteps; i++) {
    const double a = double{1.0} * i / kSteps, b = double{1.0} * (i + 1) / kSteps;
    const double t = far * (a * a + b * b) / 2, dt = far * (b * b - a * a);
    const double at[3] = {d[0] * t, r + d[1] * t, d[2] * t};
    const double out = std::sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
    const Medium m = medium(s, out - kGround);
    const Rgb lit = let_by(s, out, (at[0] * to[0] + at[1] * to[1] + at[2] * to[2]) / out);
    for (size_t k = 0; k < 3; k++) {
      const double half = std::exp(-depth[k] - m.extinction[k] * dt / 2);
      sum[k] += dt * half * lit[k] * (m.rayleigh[k] * (rayleigh + even) + m.dust * (dust + even));
      depth[k] += m.extinction[k] * dt;
    }
  }
  return sum;
}

Rgb toward(double azimuth, double elevation) {
  Rgb d{};
  look_dir(azimuth, elevation, d.data());
  return d;
}

void set_air(SkyLamp::Air& air, const FrameView& view, double elevation, double azimuth) {
  if (air.set && std::fabs(air.elevation - elevation) < kStep &&
      std::fabs(std::remainder(air.azimuth - azimuth, 2 * kPi)) < kStep &&
      air.altitude == view.altitude_m && same_air(air.style, view.style))
    return;
  air.set = true;
  air.elevation = elevation;
  air.azimuth = azimuth;
  air.altitude = view.altitude_m;
  air.style = view.style;
  const Rgb to = toward(azimuth, elevation);
  const double r = kGround + std::max(view.altitude_m, 2.0) / 1000;
  for (int p = 0; p < kUpper; p++) {
    Rgb sum{};
    for (int w = 0; w < kSkyLampWays; w++) {
      const Rgb l = air_along(
          air.style, r, ways()[static_cast<size_t>(p) * kSkyLampWays + static_cast<size_t>(w)], to);
      for (size_t k = 0; k < 3; k++) sum[k] += l[k] / kSkyLampWays;
    }
    air.light[static_cast<size_t>(p)] = sum;
  }
  const Rgb t = let_by(air.style, r, to[1]);
  std::copy(t.begin(), t.end(), air.through);
}

// The clouds' depth along `d` from the eye.
double cloud_depth(const FrameView& view, const Rgb& d) {
  constexpr double kFlattest = 0.05;
  double depth = 0;
  const int layers = std::clamp(view.clouds.count, 0, kCloudLayers);
  for (int i = 0; i < layers; i++) {
    const CloudLayer& l = view.clouds.layers[i];
    const double up = (l.base_m + l.top_m) / 2 - view.eye[1];
    if (up <= 0 || l.shadow_tau <= 0) continue;
    const double along = up / std::max(d[1], kFlattest);
    depth += l.shadow_tau * cloud_cast(l, view.eye[0] + d[0] * along, view.eye[2] + d[2] * along) /
             std::max(d[1], 0.25);
  }
  return depth;
}

void look_at_clouds(SkyLamp& lamp, const FrameView& view) {
  constexpr int kAll = kUpper * kSkyLampWays;
  const bool any = view.clouds.count > 0;
  if (!any) {
    if (lamp.clouded || !lamp.set) lamp.cloud.fill({1, 0});
    lamp.clouded = false;
    return;
  }
  const bool afresh = !lamp.clouded;
  lamp.clouded = true;
  for (int i = 0; i < (afresh ? kAll : kCloudWays); i++) {
    lamp.turn = (lamp.turn + 1) % kAll;
    const auto at = static_cast<size_t>(lamp.turn);
    const double depth = cloud_depth(view, ways()[at]);
    const double by = std::exp(-depth);
    const std::array<float, 2> now = {static_cast<float>(by),
                                      static_cast<float>((1 - by) / (1 + kSideways * depth))};
    // A way comes round every tenth of a second or so: half of what it finds, so nothing steps.
    for (size_t k = 0; k < 2; k++)
      lamp.cloud[at][k] += (now[k] - lamp.cloud[at][k]) * (afresh ? 1.0f : 0.5f);
  }
}

// A lamp's light `e` on a face turned to it, spread over the pieces about `to`, `wide` rad (its
// brightness falls as a bell on the round). Its light under the horizon is lost behind the land.
void spread(Pieces& dome, const Rgb& to, const Rgb& e, double wide) {
  const double sharp = 1 / (wide * wide);
  std::array<double, bake::kDomePieces> share{};
  double all = 0;
  for (int p = 0; p < bake::kDomePieces; p++) {
    for (int w = 0; w < kSkyLampWays; w++) {
      const Rgb& d = ways()[static_cast<size_t>(p) * kSkyLampWays + static_cast<size_t>(w)];
      const double c = d[0] * to[0] + d[1] * to[1] + d[2] * to[2];
      share[static_cast<size_t>(p)] +=
          std::exp(sharp * (c - 1)) * bake::dome_solid(p) / kSkyLampWays;
    }
    all += share[static_cast<size_t>(p)];
  }
  for (int p = 0; p < kUpper; p++)
    for (size_t k = 0; k < 3; k++)
      dome[static_cast<size_t>(p)][k] +=
          e[k] * kPi * share[static_cast<size_t>(p)] / std::max(all * bake::dome_solid(p), 1e-12);
}

Rgb on_level(const Pieces& dome) {
  Rgb sum{};
  for (int p = 0; p < kUpper; p++)
    for (size_t k = 0; k < 3; k++)
      sum[k] += dome[static_cast<size_t>(p)][k] * bake::dome_level_share(p);
  return sum;
}

double falls(double low, double high, double x) {
  const double t = std::clamp((x - low) / (high - low), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

// THE AIR'S SKY, as shown: `beam` the straight light on a face turned to it. Every light is a white
// face's luminance until the eye's exposure is on it.
void air_sky(SkyLamp& lamp, const FrameView& view, bool lay_beam, Pieces& dome, SkyLight& out) {
  const Night& n = view.night;
  const double real_el = n.moon_key ? n.sun_elevation : view.sun_elevation,
               real_az = n.moon_key ? n.sun_azimuth : view.sun_azimuth,
               real = n.moon_key ? n.sun_illuminance : view.sun_illuminance,
               moon = n.moon_illuminance;
  Pieces clear{};
  double side = 0;
  const auto add = [&](SkyLamp::Air& air, double el, double az, double light, double weighs) {
    set_air(air, view, el, az);
    double brightest = 0;
    for (size_t p = 0; p < size_t{kUpper}; p++) {
      for (size_t k = 0; k < 3; k++) clear[p][k] += air.light[p][k] * light;
      brightest = std::max(brightest, lum(air.light[p]) * light);
    }
    side += kBrightSide / 3 * weighs * brightest;
  };
  constexpr double kNightFalls = -0.32;  // rad: the sun lower than this lights no sky
  if (real > 0 && real_el > kNightFalls)
    add(lamp.sun, real_el, real_az, real, falls(-0.22, -0.01, std::sin(real_el)));
  if (moon > 0 && n.moon_elevation > 0) add(lamp.moon, n.moon_elevation, n.moon_azimuth, moon, 0.5);
  for (size_t p = 0; p < size_t{kUpper}; p++)
    for (double& c : clear[p]) c += n.dark_sky;

  // The key: its straight light on a level face, and on one turned to it.
  const SkyLamp::Air& air = n.moon_key ? lamp.moon : lamp.sun;
  const Rgb to = toward(view.sun_azimuth, view.sun_elevation);
  Rgb straight{};
  if (air.set && view.sun_elevation > -0.01)
    for (size_t k = 0; k < 3; k++) straight[k] = air.through[k] * view.sun_illuminance / kPi;
  const double height = std::max(to[1], 0.0), cover = std::clamp(view.weather.cover, 0.0, 1.0);
  const Rgb open = on_level(clear);
  Rgb whole{};  // the clear day's light on level ground
  for (size_t k = 0; k < 3; k++) whole[k] = straight[k] * height + open[k];

  // What the eye makes of it (frame.wgsl's white_luminance and exposure_at).
  Rgb level{};
  const double deck_light = view.weather.deck_light * lum(whole);
  const double deck_mean = 1 + (view.weather.deck_zenith - 1) * 0.8;
  for (size_t k = 0; k < 3; k++)
    level[k] = straight[k] * height * view.weather.sun_pass + open[k] * (1 - cover) +
               view.weather.deck_tint[k] * deck_light * deck_mean * cover;
  side *= 1 - cover;
  const double base = lum(level), four = base * base * base * base + side * side * side * side;
  const double white = std::max({std::sqrt(std::sqrt(four)) + view.lamp_lux / (kSunLux * kPi),
                                 view.adapt_cd / kSunLux, 1e-4 / (kPi * kSunLux)});
  const double lux = white * kPi * kSunLux;
  const double shows = (kWhiteKey + (kDeckKey - kWhiteKey) * cover) / white *
                       (lux < kAdaptLux ? std::pow(lux / kAdaptLux, 1 - kAdaptGain) : 1.0) *
                       view.sky_lift;
  out.white = shows * white / kWhiteKey;

  // The clouds before the key.
  double depth = 0;
  if (view.clouds.count > 0 && to[1] > 0) {
    constexpr double kAbout = 0.02;  // rad: a cloud's edge comes over a map no faster than this
    for (int i = 0; i < 5; i++) {
      Rgb d = to;
      if (i > 0) d[i < 3 ? 0 : 2] += (i & 1) != 0 ? kAbout : -kAbout;
      depth += cloud_depth(view, d) / 5;
    }
  }
  out.pass = std::exp(-depth);
  const double ahead = (1 - out.pass) * std::exp(-0.3 * depth) * 0.8;

  for (size_t p = 0; p < size_t{kUpper}; p++) {
    double by = 0, belly = 0;
    for (size_t w = 0; w < size_t{kSkyLampWays}; w++) {
      by += double{lamp.cloud[p * kSkyLampWays + w][0]} / kSkyLampWays;
      belly += double{lamp.cloud[p * kSkyLampWays + w][1]} / kSkyLampWays;
    }
    const double up = std::sqrt(std::max(ways()[p * kSkyLampWays][1], 0.0));
    const double deck = deck_light * (1 + (view.weather.deck_zenith - 1) * up);
    for (size_t k = 0; k < 3; k++) {
      double c = clear[p][k] * by + whole[k] * belly;
      c += (view.weather.deck_tint[k] * deck - c) * cover;
      dome[p][k] = kBrightest * (1 - std::exp(-c * shows / kBrightest));
    }
  }
  const double turned = lum(straight) * view.weather.sun_pass * shows;
  const double held = turned > 0 ? kMostBeam * (1 - std::exp(-turned / kMostBeam)) / turned : 0;
  for (size_t k = 0; k < 3; k++) out.beam[k] = straight[k] * view.weather.sun_pass * shows * held;
  if (ahead > 1e-3)
    spread(dome, to, {out.beam[0] * ahead, out.beam[1] * ahead, out.beam[2] * ahead},
           0.35 + 0.25 * std::sqrt(depth));
  for (double& c : out.beam) c *= out.pass;
  std::copy(to.begin(), to.end(), out.toward);
  if (lay_beam && lum({out.beam[0], out.beam[1], out.beam[2]}) > 0)
    spread(dome, to, {out.beam[0], out.beam[1], out.beam[2]}, kSunWide);
  const Rgb ground = on_level(dome);
  for (size_t k = 0; k < 3; k++)
    dome[bake::kDomeUnder][k] = view.style.floating > 0.5 ? ground[k] : ground[k] * kGroundGives;
}

Rgb rgb(const PaintColour& c) { return {c.r, c.g, c.b}; }
void toward_colour(Rgb& c, const Rgb& to, double share) {
  for (size_t k = 0; k < 3; k++) c[k] += (to[k] - c[k]) * share;
}

// How much of a lobe there is along `d` (sky_paint.wgsl's `lobe_at` without its torn edge).
double lobe(const PaintLobe& l, const Rgb& d) {
  const Rgb to = toward(l.heading, l.elevation);
  const double flat = std::max(std::hypot(to[0], to[2]), 1e-6);
  const Rgb across = {to[2] / flat, 0, -to[0] / flat};
  const Rgb up = {to[1] * across[2], to[2] * across[0] - to[0] * across[2], -to[1] * across[0]};
  const auto dot = [&](const Rgb& a) { return a[0] * d[0] + a[1] * d[1] + a[2] * d[2]; };
  const double side = std::atan2(dot(across), dot(to)) / std::max(l.wide, 0.1),
               over = std::asin(std::clamp(dot(up), -1.0, 1.0));
  return std::exp(-std::pow(std::hypot(side, over) / std::max(l.radius, 1e-3), l.hard));
}

// A PAINTED SKY's colour along `d`, its sheets' folds evened out.
Rgb painted_along(const SkyPaint& p, const Rgb& d, const Rgb& turned) {
  const double el = std::asin(std::clamp(d[1], -1.0, 1.0));
  Rgb light{}, c = rgb(p.zenith);
  double gather = 0, gap = 0;
  for (const PaintLobe& l : p.lobes) {
    if (l.kind == PaintLobeKind::none) continue;
    const double g = lobe(l, l.kind == PaintLobeKind::light ? turned : d);
    if (l.kind == PaintLobeKind::smoke) gather = std::max(gather, g);
    if (l.kind == PaintLobeKind::gap) gap = std::max(gap, g);
    if (l.kind != PaintLobeKind::light) continue;
    // Rays fan out of the middle: between them its glow is dimmer.
    const Rgb own = rgb(l.colour);
    for (size_t k = 0; k < 3; k++) light[k] += own[k] * g * (1 - 0.25 * l.rays);
  }
  toward_colour(c, rgb(p.horizon), std::exp(-std::max(el, 0.0) / std::max(p.horizon_height, 1e-3)));
  toward_colour(c, rgb(p.below), 1 - std::exp(std::min(el, 0.0) / std::max(p.below_depth, 1e-3)));
  for (size_t k = 0; k < 3; k++) c[k] += light[k];
  for (int i = 0; i < kPaintSheets; i++) {
    const PaintSheet& s = p.sheets[i];
    if (s.strength <= 0) continue;
    const double want =
        std::clamp(s.cover + (i == kPaintSheets - 1 ? gather : 0), 0.0, 1.0) * (1 - gap);
    const double melt = s.melt > 0 ? std::exp(-d[1] * d[1] / (s.melt * s.melt)) : 0;
    const double cover = want * s.strength * (1 - 0.4 * s.pits) * (1 - melt) *
                         (1 - s.open * falls(0.72, 0.99, d[1]));
    const Rgb dark = rgb(s.dark), body = rgb(s.body), lit = rgb(s.lit);
    for (size_t k = 0; k < 3; k++) {
      const double own = (s.add ? 0.5 * dark[k] + 0.2 * body[k] + 0.15 * lit[k]
                                : 0.25 * dark[k] + 0.5 * body[k] + 0.25 * lit[k]) +
                         0.6 * s.takes * light[k];
      c[k] = c[k] * (1 - (s.add ? 0 : cover)) + own * cover;
    }
  }
  return c;
}

void painted_sky(const FrameView& view, Pieces& dome) {
  const SkyPaint& p = view.style.paint;
  // Its lights turn with the stars (sky_paint.wgsl's `turn_by`).
  float rows[kPaintRows][4];
  paint_rows(p, view.time_s, view.toe, rows);
  const float* q = rows[3 + 8 * kPaintSheets + 3 * kPaintLobes + 3];
  const auto turn = [&](const Rgb& v) {
    const Rgb c = {q[1] * v[2] - q[2] * v[1] + q[3] * v[0], q[2] * v[0] - q[0] * v[2] + q[3] * v[1],
                   q[0] * v[1] - q[1] * v[0] + q[3] * v[2]};
    return Rgb{v[0] + 2 * (q[1] * c[2] - q[2] * c[1]), v[1] + 2 * (q[2] * c[0] - q[0] * c[2]),
               v[2] + 2 * (q[0] * c[1] - q[1] * c[0])};
  };
  for (int i = 0; i < bake::kDomePieces; i++) {
    Rgb& sum = dome[static_cast<size_t>(i)];
    for (int w = 0; w < kSkyLampWays; w++) {
      const Rgb& d = ways()[static_cast<size_t>(i) * kSkyLampWays + static_cast<size_t>(w)];
      Rgb c = painted_along(p, d, turn(d));
      // The land stands before the sky, black against it.
      if (p.land > 0 && d[1] >= 0)
        toward_colour(c, rgb(p.land_far),
                      std::clamp(p.land / std::max(d[1], 1e-3) - 0.5, 0.0, 1.0));
      for (size_t k = 0; k < 3; k++) sum[k] += std::min(c[k], 1.0) / kSkyLampWays;
    }
  }
  for (const PaintBall& b : p.balls) {
    if (b.radius <= 0) continue;
    // Its face is a quarter as bright as its tint (paint_light), over the round it fills.
    const double e = 0.25 * b.radius * b.radius;
    spread(dome, turn(toward(b.heading, b.elevation)), {b.tint.r * e, b.tint.g * e, b.tint.b * e},
           std::max(b.radius, 0.25));
  }
}

}  // namespace

const SkyLight& update_sky_lamp(SkyLamp& lamp, const FrameView& view, const SkyLampSpec& spec) {
  SkyLight& out = lamp.light;
  Pieces dome{};
  out.pass = 1;
  std::fill_n(out.beam, 3, 0.0);
  if (view.style.paint.on > 0) {
    painted_sky(view, dome);
  } else {
    look_at_clouds(lamp, view);
    air_sky(lamp, view, spec.beam, dome, out);
  }
  lamp.set = true;
  const double level = lum(on_level(dome));
  const double seen = std::max(level, 1e-4), wants = spec.strength * std::pow(seen, spec.curve),
               most = std::max(spec.most, 1e-3);
  const double gives = most * (1 - std::exp(-wants / most)) / seen;
  for (size_t p = 0; p < dome.size(); p++)
    for (size_t k = 0; k < 3; k++)
      out.dome.light[p][k] = static_cast<float>(std::max(dome[p][k] * gives, 0.0));
  for (double& c : out.beam) c *= gives;
  out.level = level * gives;
  return out;
}

SkyLight sky_light(const FrameView& view, const SkyLampSpec& spec) {
  SkyLamp lamp;
  return update_sky_lamp(lamp, view, spec);
}

}  // namespace ge::render
