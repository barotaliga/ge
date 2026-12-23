// THE LIVING LIGHT ON WATER, SLIME AND LAVA: a pool's grid of light (relight/pool.hpp) as a frame
// shows it, laid on a body with `set_water_light` or `set_liquid_light`. It takes the place of the
// body's one grey `room`: each spot of the surface, its scum and foam, the water's own colour and
// the walls it mirrors where nothing better is seen, takes the light that falls there.
//
// A frame, for each body on the screen: relight::light_pool with the frame's lamps' levels and its
// guests, `show_pool` with the walls' own settings, then the body's setter. It costs the CPU a few
// microseconds a pool and the GPU one read a pixel out of the body's block; no texture, no pass.
//
// ge:summary A pool's living light as a frame shows it: the grid packed for a liquid's shader
// ge:keywords pool-light show_pool PoolShown PoolGpu living-light water slime lava room-light
// ge:skill render water
// ge:test tests/render_pool_light_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "relight/pool.hpp"

namespace ge::render {

// As the shaders read it (wgsl/pool_light.wgsl), after a body's own block.
struct PoolGpu {
  float info[4] = {0, 0, 0, 0};               // points along x, along z, 1: there is a grid; 0
  uint32_t light[relight::kPoolPoints] = {};  // x fastest, rgb9e5: shares of the frame's white
};

// `light` (relight::light_pool's) shown `bright` times and opened up in the dark by `dark`, as the
// walls beside it are (RelightSettings::bright, dark). An empty pool: no grid.
PoolGpu show_pool(const relight::PoolLight& pool, std::span<const float> light, float bright,
                  float dark);

}  // namespace ge::render
