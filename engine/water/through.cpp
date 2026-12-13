// The bent path of light across a water surface (through.hpp).
//
// ge:summary Light across a water surface on the CPU: Snell's crossing, Fresnel, lens, extinction
// ge:keywords water refraction snell bent-path through-water light_across fresnel lens extinction
// ge:skill water
// ge:test tests/water_through_test.cpp
#include "water/through.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::water {

namespace lm = core::libm;

double water_transmission(double cos_air) {
  const double m = 1 - std::clamp(cos_air, 0.0, 1.0);
  return 1 - (0.02 + 0.98 * m * m * m * m * m);
}

Crossing light_across(const double light[3], const double p[3], const SurfacePool& pool) {
  Crossing out;
  const double y0 = pool.level;
  const bool lamp_under = light[1] < y0;
  const double to[3] = {light[0] - p[0], light[1] - p[1], light[2] - p[2]};
  const double straight = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
  for (int i = 0; i < 3; ++i) {
    out.at[i] = p[i];
    out.from[i] = straight > 1e-9 ? to[i] / straight : (i == 1 ? 1 : 0);
  }
  if (lamp_under == (p[1] < y0)) return out;
  // The end under the water must lie in the pool.
  const double* wet = lamp_under ? light : p;
  const double* dry = lamp_under ? p : light;
  if (wet[0] < pool.box[0] || wet[0] > pool.box[2] || wet[2] < pool.box[1] || wet[2] > pool.box[3])
    return out;
  const double ha = std::max(dry[1] - y0, 1e-4);
  const double hw = std::max(y0 - wet[1], 1e-4);
  const double sx = wet[0] - dry[0], sz = wet[2] - dry[2];
  const double reach = std::sqrt(sx * sx + sz * sz);
  const double ux = reach > 1e-9 ? sx / reach : 1, uz = reach > 1e-9 ? sz / reach : 0;
  // Where it crosses, x m from the dry end along the plan: least time, by halving.
  double lo = 0, hi = reach;
  for (int i = 0; i < 40; ++i) {
    const double x = 0.5 * (lo + hi), r = reach - x;
    const double f = x / std::sqrt(x * x + ha * ha) - kWaterIndex * r / std::sqrt(r * r + hw * hw);
    (f > 0 ? hi : lo) = x;
  }
  const double x = 0.5 * (lo + hi);
  const double s[3] = {dry[0] + ux * x, y0, dry[2] + uz * x};
  const double in_air = std::sqrt(x * x + ha * ha);
  const double in_water = std::sqrt((reach - x) * (reach - x) + hw * hw);
  const double seems = (in_air + in_water / kWaterIndex) * (lamp_under ? kWaterIndex : 1);
  const double lens = std::clamp(straight * straight / std::max(seems * seems, 1e-12), 0.2, 5.0);
  out.crosses = true;
  const double back[3] = {s[0] - p[0], s[1] - p[1], s[2] - p[2]};
  const double bl = std::sqrt(back[0] * back[0] + back[1] * back[1] + back[2] * back[2]);
  for (int i = 0; i < 3; ++i) {
    out.at[i] = s[i];
    out.from[i] = bl > 1e-9 ? back[i] / bl : out.from[i];
  }
  out.near = lamp_under ? in_water : in_air;
  out.far = lamp_under ? in_air : in_water;
  out.share = water_transmission(ha / in_air) * lm::exp(-pool.extinction * in_water) * lens;
  return out;
}

Crossing light_across(const double light[3], const double p[3],
                      std::span<const SurfacePool> pools) {
  for (const SurfacePool& pool : pools) {
    const Crossing c = light_across(light, p, pool);
    if (c.crosses) return c;
  }
  return light_across(light, p, SurfacePool{{0, 0, -1, -1}, -1e300, 0});
}

}  // namespace ge::water
