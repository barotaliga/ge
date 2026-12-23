// A BLAST UNDER WATER (docs/rendering.md § Gas globes): no fireball and no smoke, since there is no
// air to burn. The hot gas pushes the water back into one globe that flashes white inside, swells,
// is crushed back to a fraction by the weight round it, swells again smaller, and then tears into a
// few big bubbles that wobble up to the surface and burst there.
//
// One blast is ONE RECORD, written as it goes off; the shader ages it (render/gas_globe.wgsl), so
// a frame with globes about costs one draw and a frame without one nothing.
//
// - `globe_radius` is the swelling and crushing, the shader's twin, for tests and for a game that
//   times its sounds and its ring on the surface: the first beat is the longest and the widest.
//
// ge:summary A blast under water: the gas globe's record, its two beats, its bubbles, and the pass
// ge:keywords render explosion underwater water gas globe bubble bubbles blast rocket grenade
// ge:keywords add_globe prepare_globes draw_globes globe_radius collapse pulse
// ge:skill render
// ge:test tests/render_gas_globe_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

struct GasGlobe {
  double at[3] = {0, 0, 0};         // world m: its middle at its widest, clear of the wall it met
  double radius_m = 0.8;            // at its widest
  double surface_y = 1e9;           // the water's surface over it: its bubbles burst there
  double born_s = 0;                // the clock it went off at
  uint32_t seed = 0;                // its lumps and its bubbles
  float light[3] = {1, 1, 1};       // the light round it, whites (a lightmap's 1: as painted)
  float tint[3] = {0.7f, 0.9f, 1};  // what the water leaves of white over a metre or two
};

inline constexpr double kGlobeLife = 4.5;               // the last bubble gone, s
inline constexpr double kGlobeBeatS[2] = {0.19, 0.13};  // each swelling and crushing, s

// The globe's radius `age` s after the blast, in shares of its widest; 0 once it has torn.
double globe_radius(double age);

// render/gas_globe.wgsl's `Globe`, field for field.
struct GpuGlobe {
  float at[3], born;
  float light[3], radius;
  float tint[3], surface_y;
  uint32_t seed, pad[3];
};
static_assert(sizeof(GpuGlobe) == 64);

inline constexpr uint32_t kMaxGlobes = 16;  // about at once: the oldest is written over

struct GasGlobes {
  std::array<GpuGlobe, kMaxGlobes> ring{};
  uint64_t added = 0, sent = 0;
  uint64_t from = 0;  // the oldest still about
  double epoch = 0;
  uint32_t height = 0;
  wgpu::Buffer params, list;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0;
};

void create_globes(gpu::Device& device, gpu::PipelineSet& pipelines, GasGlobes& g,
                   const wgpu::BindGroupLayout& frame);
void bind_globe_targets(gpu::Device& device, GasGlobes& g, const FrameTargets& targets);
void add_globe(GasGlobes& g, const GasGlobe& globe);
void clear_globes(GasGlobes& g);  // a new map
inline bool globes_live(const GasGlobes& g) { return g.from < g.added; }

void prepare_globes(gpu::Device& device, GasGlobes& g, const FrameView& view);
void draw_globes(const GasGlobes& g, const gpu::PipelineSet& pipelines, OverPass& over,
                 const wgpu::BindGroup& frame);

}  // namespace ge::render
