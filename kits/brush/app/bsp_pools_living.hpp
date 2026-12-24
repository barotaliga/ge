// THE LIVING LIGHT ON A MAP'S WATER (r_living; relight/pool.hpp, render/pool_light.hpp): every
// body of water (bsp_liquids.hpp) lit by the lamps that reach it, each spot as it
// lies to them, in place of the one grey the lightmaps gave the whole pool. A lamp that flickers or
// is switched off does the same on the water under it, and a rocket's light runs over it.
//
// A LOAD: the grids are worked out on a thread of their own once the map's light is there
// (bsp_living.hpp), and again for the whole light after the rough one; until then the pools keep
// the grey. Water the map raises or drains takes its grid with it and has a new one once it
// rests.
//
// A FRAME: `light_living_pools` after `light_rooms`, before the liquids are prepared. A pool out of
// sight is left as it was. With the living light off every body has its grey back.
//
// Lava and slime have none: they glow, and are lamps of their room. A coloured room's light on lava
// turned its orange melt pink, and a bright one's made slime a flat neon yellow.
//
// ge:summary The living light on a classic map's water: a grid a pool, kept a frame
// ge:keywords living-light r_living pool-light light_living_pools living-pools water
// ge:keywords lamp-flicker rocket-light
// ge:skill brush water render
// ge:test tests/brush_living_pools_test.cpp
#pragma once

#include <atomic>
#include <future>
#include <memory>
#include <span>
#include <vector>

#include "bake/scene.hpp"
#include "brush/app/bsp_liquids.hpp"
#include "brush/living.hpp"
#include "relight/pool.hpp"

namespace ge::brush::app {

struct BspDraw;
struct Options;

struct LivingPools {
  LivingPools() = default;
  LivingPools(const LivingPools&) = delete;  // `job` reads `stop` where it stands
  LivingPools& operator=(const LivingPools&) = delete;
  ~LivingPools() { stop = true; }

  bool wait = false;                         // the frame waits for the grids (a lab's pictures)
  std::atomic<bool> stop{false};             // read by `job`: stands before it
  std::shared_ptr<const LivingLight> light;  // what `job` or else `grids` was worked out from
  std::vector<double> levels;                // the bodies' then, m
  std::vector<double> last;                  // and the frame before's
  std::vector<relight::PoolLight> grids;     // a body's, in the world's order; empty: its grey
  std::future<std::vector<relight::PoolLight>> job;
  bool laid = false;           // some body wears its grid
  std::vector<float> shining;  // scratch
};

// The grid of each body of `world` where it stands now, its light `light`'s: a pool the day itself
// lights (LiquidWorld::open, PoolSite::sky) without the sun and the sky, which its shader adds.
// Reads `map` and `light` alone; ends early, with grids missing, once `stop` is set.
std::vector<relight::PoolLight> living_pools(const Map& map, const LivingLight& light,
                                             std::span<const relight::PoolSpec> specs,
                                             const std::atomic<bool>* stop = nullptr);
// What `living_pools` is asked for: a body each, in the world's order (an empty box: none, not
// water).
std::vector<relight::PoolSpec> pool_specs(const LiquidWorld& world);

// The frame's light on the bodies, the lamps at the levels `stage_bsp_living` found. `guests`: the
// moment's lights (rockets, blasts), as the walls take them.
void light_living_pools(LivingPools& pools, const Map& map, const BspDraw& draw,
                        const Options& options, render::Water& water, const LiquidWorld& world,
                        const LiquidRows& rows, std::span<const bake::Light> guests);

}  // namespace ge::brush::app
