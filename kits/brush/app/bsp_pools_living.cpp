// The pools' grids worked out beside the game, and laid on the bodies each frame
// (bsp_pools_living.hpp).
//
// ge:summary Defines living_pools, pool_specs and light_living_pools: the living light on water
// ge:keywords living-light pool-light light_living_pools pool_specs build_pool show_pool
// ge:skill brush water render
// ge:test tests/brush_living_pools_test.cpp
#include "brush/app/bsp_pools_living.hpp"

#include <chrono>
#include <cmath>
#include <system_error>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_living.hpp"
#include "prof/zones.hpp"
#include "render/pool_light.hpp"

namespace ge::brush::app {

namespace {

constexpr double kUnder = 0.1;   // m: a spot is of the pool with its liquid this far under the top
constexpr double kMoved = 0.25;  // m: a pool that came to rest this far off has a new grid

// The grids that are ready taken, and the work begun for a light or a level they are not of.
void step_grids(LivingPools& p, const Map& map, const std::shared_ptr<const LivingLight>& light,
                const LiquidWorld& lw) {
  const size_t bodies = lw.world.bodies.size();
  bool rests = p.last.size() == bodies, moved = p.levels.size() != bodies;
  p.last.resize(bodies);
  for (size_t i = 0; i < bodies; ++i) {
    const double level = lw.world.bodies[i].level;
    rests = rests && level == p.last[i];
    moved = moved || std::abs(level - p.levels[i]) > kMoved;
    p.last[i] = level;
  }
  const bool stale = p.light != light || (moved && rests);
  if (p.job.valid()) {
    if (p.light != light) p.stop = true;  // of a light no longer shown
    if (p.wait) p.job.wait();
    if (p.job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    std::vector<relight::PoolLight> made = p.job.get();
    if (!p.stop) p.grids = std::move(made);
    p.stop = false;
  }
  if (!stale) return;
  p.light = light;
  p.levels = p.last;
  const auto work = [&map, light, specs = pool_specs(lw), stop = &p.stop] {
    GE_ZONE("load.living_pools");
    return living_pools(map, *light, specs, stop);
  };
  try {
    p.job = std::async(std::launch::async, work);
  } catch (const std::system_error&) {
    p.grids.clear();  // no thread: the pools keep their grey
    return;
  }
  if (p.wait) p.grids = p.job.get();
}

}  // namespace

std::vector<relight::PoolSpec> pool_specs(const LiquidWorld& lw) {
  std::vector<relight::PoolSpec> out(lw.world.bodies.size());
  for (size_t i = 0; i < out.size(); ++i) {
    if (lw.kinds[i] == kLava) continue;
    relight::PoolSpec& s = out[i];
    std::copy_n(lw.world.bodies[i].box, 4, s.box);
    s.level = lw.world.bodies[i].level;
    s.day = lw.open[i] <= 0 && lw.sites[i].sky <= 0;
  }
  return out;
}

std::vector<relight::PoolLight> living_pools(const Map& map, const LivingLight& light,
                                             std::span<const relight::PoolSpec> specs,
                                             const std::atomic<bool>* stop) {
  std::vector<relight::PoolLight> out(specs.size());
  for (size_t i = 0; i < specs.size() && !(stop != nullptr && *stop); ++i) {
    relight::PoolSpec s = specs[i];
    s.stop = stop;
    // A brush model's liquid is in no leaf of the map: the solver finds what of it lies in rock.
    const double x = 0.5 * (s.box[0] + s.box[2]), z = 0.5 * (s.box[1] + s.box[3]);
    if (liquid(cell_of(map, x, s.level - kUnder, z)))
      s.open = [&map, level = s.level](double at_x, double at_z) {
        return liquid(cell_of(map, at_x, level - kUnder, at_z));
      };
    out[i] = relight::build_pool(light.field, light.world.scene, light.tree, s);
  }
  return out;
}

void slime_light(std::span<float> light) {
  for (size_t i = 0; i + 3 <= light.size(); i += 3) {
    float* const e = &light[i];
    const float grey = 0.2126f * e[0] + 0.7152f * e[1] + 0.0722f * e[2];
    const float eased = 1 / (1 + grey / kSlimeMost);
    for (int k = 0; k < 3; ++k) e[k] = (grey + (e[k] - grey) * kSlimeTint) * eased;
  }
}

void light_living_pools(LivingPools& p, const Map& map, const BspDraw& draw, const Options& o,
                        render::Water& water, render::Liquids& liquids, const LiquidWorld& lw,
                        const LiquidRows& rows, std::span<const bake::Light> guests) {
  const bool on = living_now(draw, o);
  if (!on && !p.laid) return;
  GE_ZONE("bsp.living_pools");
  if (on) step_grids(p, map, draw.living->light, lw);
  p.laid = false;
  // The slots are the bodies in the world's order, the water's and the rest's (add_bsp_liquids).
  size_t wet = 0, thick = 0;
  for (size_t i = 0; i < lw.kinds.size(); ++i) {
    const bool is_water = lw.kinds[i] == kWater;
    const size_t at = is_water ? wet++ : thick++;
    if (lw.kinds[i] == kLava) continue;
    if (at >= (is_water ? water.bodies.size() : liquids.bodies.size())) continue;
    const bool lit = on && i < p.grids.size() && !p.grids[i].empty();
    p.laid = p.laid || lit;
    if (on && (is_water ? water.bodies[at].hidden : liquids.bodies[at].hidden)) continue;
    render::PoolGpu shown;
    if (lit) {
      const LivingLight& light = *draw.living->light;
      const std::optional<bake::SkyDome>& sky = draw.living->sky;
      relight::light_pool(p.grids[i], draw.living->levels, guests, light.world.scene,
                          guests.empty() ? nullptr : &light.tree, p.shining, sky ? &*sky : nullptr);
      if (!is_water) slime_light(p.shining);
      shown =
          render::show_pool(p.grids[i], p.shining,
                            static_cast<float>(o.living_bright * (is_water ? rows.water_lit : 1)),
                            static_cast<float>(o.living_dark));
    }
    if (is_water) {
      render::set_water_light(water, static_cast<int>(at), shown);
    } else {
      render::set_liquid_light(liquids, static_cast<int>(at), shown);
    }
  }
}

}  // namespace ge::brush::app
