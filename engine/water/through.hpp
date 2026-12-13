// LIGHT ACROSS A WATER SURFACE (docs/water.md § Light through the surface), on the CPU: the
// same bent path the renderer's render/wgsl/through_water.wgsl takes, for a game that lights or
// shadows things itself (a figure lit by the lamps round it). A lamp on one side of a pool's
// level reaches a point on the other along two straight halves meeting where Snell's law holds
// (n_air sin a = n_water sin w, n = 1.333; Fermat's least time, found by halving along the plan).
// The answer is where the path crosses, the way the light arrives at the point (from the
// crossing, not from the lamp), and the share of a straight line's light that gets through:
// Fresnel's transmission at the angle in air, the surface's lens (the light falls off with the
// way it seems to come, in air + in water / n going in, n times that coming out, rather than the
// straight line's length) and the water's extinction over its way through it. A still surface:
// the renderer's ripples only move shadows' edges and caustics, which a figure's light leaves out.
//
// Positions are world m with y up. Pure: the same inputs give the same bits.
//
// ge:summary Light across a water surface on the CPU: the bent path, its crossing, the share
// ge:keywords water refraction snell fermat bent-path through-water light_across fresnel lens
// ge:keywords extinction pool crossing figure-light
// ge:skill water
// ge:test tests/water_through_test.cpp
#pragma once

#include <span>

namespace ge::water {

inline constexpr double kWaterIndex = 1.333;

// A pool: its plan (x0, z0, x1, z1, world m), its surface's height and the light's own fall in
// its water (1/m).
struct SurfacePool {
  double box[4] = {0, 0, 0, 0};
  double level = 0;
  double extinction = 0;
};

// The bent path from a lamp to a point: `crosses` false when no pool's surface lies between them
// (then the rest is the straight line's: `at` the point, `from` toward the lamp, `share` 1).
struct Crossing {
  bool crosses = false;
  double at[3] = {0, 0, 0};    // where the path crosses the surface, world m
  double from[3] = {0, 1, 0};  // unit: the way toward the light at the point
  double share = 1;            // of the straight line's light that arrives
  double near = 0;             // m: the lamp's half, lamp to crossing
  double far = 0;              // m: the point's half, crossing to point
};

// Fresnel's transmission into or out of water for a ray at `cos_air` to the normal on the air
// side (unpolarised, Schlick's form; 0.98 head on).
double water_transmission(double cos_air);

// The bent path from `light` to `p` through `pool`'s surface.
Crossing light_across(const double light[3], const double p[3], const SurfacePool& pool);
// The same through the first of `pools` whose surface lies between them.
Crossing light_across(const double light[3], const double p[3], std::span<const SurfacePool> pools);

}  // namespace ge::water
