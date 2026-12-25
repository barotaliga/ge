// THE AIR OVER A LAVA (docs/liquids.md § The air over a lava): the smoke a melt gives off, lit from
// below by that melt. A pool's own air, not a fog laid over it: where the lake (render/lava.hpp)
// lies open the smoke rises and glows, where a raft covers it the air is dark, and as the rafts
// move, founder and break the smoke over them goes with them.
//
// - THE MAP (lava_air_map.wgsl), a pool's: over the pool and a margin of nothing round it, how
//   brightly each cell of the melt shines up, how much smoke it gives off, how open it lies and how
//   high the air over it stands, read from the lake's rafts and heat map each frame, with mips. A
//   point `h` m up reads the mip as wide as `h`: that is how much of the melt it sees.
// - THE MARCH (lava_air.wgsl): a box over the pool, one ray a block of `block` pixels, into a
// coarse
//   target; the smoke's extinction from the map and a climbing noise, its light from the map alone.
// - LAID ON THE PICTURE (lava_air_up.wgsl) in the liquids' pass, after the surfaces and the haze
//   that bends what stands behind them.
// - HOW HIGH: `kAirTop` m over the melt, or under a floor or a bridge (`set_air_tops`: a grid over
//   the pool's box, a byte a cell), so no smoke stands over what covers the lava. The heat haze
//   is held by the same tops (render/lava_heat.hpp).
// - A LOOK's `FumeLook` (render/liquid.hpp) is the smoke's: `density` its extinction in a plume,
//   `scale_m` how fast it thins with height, `drift_mps` how fast it climbs, `albedo` its grey and
//   `glow_lit` its light's gain. Nothing is kept from frame to frame, so nothing smears.
//
// ge:summary The smoke over a lava pool: a map of the melt under it, a coarse march, the embers
// ge:keywords render lava air smoke haze fumes glow volumetric march plume billow coarse upsample
// ge:keywords lit-from-below air-map mips tops ceiling set_air_tops prepare_lava_air
// ge:skill render water
// ge:test tests/render_lava_air_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/lava.hpp"

namespace ge::render {

inline constexpr double kAirTop = 5.0;        // m: how high the air stands over an open melt
inline constexpr double kAirTopStep = 0.05;   // m a unit of a top's byte (lava_air_map.wgsl's)
inline constexpr uint8_t kAirOpen = 255;      // a top's byte with nothing over it
inline constexpr double kAirCell = 0.25;      // m: the map's least cell
inline constexpr double kAirMargin = 3.0;     // m: of nothing round the pool in its map
inline constexpr uint32_t kAirMapMost = 160;  // the map's most cells a side
inline constexpr uint32_t kEmbers = 320;      // the flecks aloft in the square round the eye
inline constexpr uint32_t kEmberVertices = 6;
inline constexpr uint32_t kAirMips = 5;  // the map's sides are whole multiples of 2^(this - 1)

// A pool's map laid out: its cells, a cell's width and its corner in the world.
struct AirMapShape {
  uint32_t nx = 16, nz = 16;
  double cell = kAirCell;
  double x = 0, z = 0;
};
AirMapShape air_map_shape(const std::array<double, 4>& box);

// A pool whose air is drawn this frame.
struct AirPool {
  int lake = 0;                    // its lake (render/lava.hpp)
  std::array<double, 4> box{};     // x0, z0, x1, z1
  std::array<double, 2> offset{};  // tile = world + offset
  double kelvin = 1423;            // the melt's
  double density = 0;              // 1/m (FumeLook's fields from here)
  double scale_m = 1;
  double climb_mps = 0.5;
  double gain = 1;
  std::array<double, 3> albedo{};
};

struct LavaAir {
  wgpu::BindGroupLayout map_layout, half_layout, march_layout, up_layout;
  uint32_t p_map = 0, p_half = 0, p_march = 0, p_up = 0, p_ember = 0;
  uint32_t block = 2;  // pixels a side a ray stands for (`create_lava_air_targets` picks it)
  wgpu::Texture gas, depth;
  wgpu::TextureView gas_view, depth_view;
  wgpu::BindGroup up_group;
  struct Pool {
    AirMapShape shape;
    int lake = -1;              // the lake its groups read
    std::vector<uint8_t> tops;  // nx * nz bytes, x fastest; empty: all open
    int tops_x = 0, tops_z = 0;
    bool tops_new = true;
    bool wanted = false;  // this frame's
    wgpu::Buffer row, march_row, tops_buffer;
    wgpu::Texture heat;    // the heat haze's cover (render/lava_heat.hpp); 1 x 1: open all over
    bool heat_new = true;  // its tops have changed since it was laid
    wgpu::Texture map;
    wgpu::BindGroup map_groups[2], march_group;  // reading heat map 0 or 1
    std::vector<wgpu::BindGroup> halves;
  };
  std::vector<Pool> pools;  // by the liquids' body index; a slime's holds the heat cover alone
};

void create_lava_air(gpu::Device& device, gpu::PipelineSet& pipelines, LavaAir& air,
                     const wgpu::BindGroupLayout& frame, const wgpu::BindGroupLayout& body);
// The coarse targets for a frame of `targets`' size; `scene_depth` the scene's copied depth.
void create_lava_air_targets(gpu::Device& device, LavaAir& air, const FrameTargets& targets,
                             const wgpu::TextureView& scene_depth);
// How high the air stands over body `index` (kAirTopStep m a unit over the melt, kAirOpen
// for as high as it goes, 0 none), a grid over its box, x fastest; an empty span: open all over.
void set_air_tops(LavaAir& air, int index, int nx, int nz, std::span<const uint8_t> tops);
// Lays body `index`'s heat cover (`Pool::heat`) from its tops when they have changed; whether the
// texture is another than before, so that what binds it is made anew.
bool prepare_heat_cover(gpu::Device& device, LavaAir& air, int index,
                        const std::array<double, 4>& box);
// Body `index`'s air this frame, after prepare_lava has stepped its lake.
void prepare_air_pool(gpu::Device& device, LavaAir& air, const Lava& lava, int index,
                      const AirPool& pool, double ahead);
// The wanted pools' maps, inside the compute pass that has just stepped the lakes' own.
void encode_air_maps(const LavaAir& air, const Lava& lava, const gpu::PipelineSet& pipelines,
                     wgpu::ComputePassEncoder& pass, FrameRecorder& rec);

}  // namespace ge::render
