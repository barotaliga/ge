// THE LIVING SHEET (docs/water.md § The living sheet): the water's surface as one simulated field
// round the eye, shared by everything that draws water (the surface from above and from below, the
// light on the bed, the shafts under it, the light it throws on the walls).
//
// - A SHEET is the water of one level: every body at it (a pool a bridge cuts in two is one
//   water). The kWaterSheets levels nearest the eye that may be seen have one of their own; a body
//   past them reads the sea of another's.
// - ITS FIELD (render/water_sheet.wgsl): a fine torus of 256 x 256 texels of 4 cm and a wide one of
//   18 cm (up to 72 on open water), stepped exactly in the frequency domain, so a step costs the
//   same whatever swims, splashes or rains on it; two finer tiles carry the ripples of 4 to 12 cm.
// - ITS WALLS (render/water_plan.hpp): waves turn back off them.
// - THE RINGS the game sets off (water/wake.hpp) are handed to the field once each, at their own
//   ages, and run on in it: they cross, turn back off the walls and die away together.
// - ITS LIGHT (render/water_net.wgsl): what the surface focuses under it and throws over it.
// - A CUT (the first frame, a clock that jumps, an eye that does): the sea laid anew and the last
//   second's rings run up through a few long steps, so a single frame looks as the thousandth.
//
// ge:summary The living water sheet: a simulated surface round the eye, its walls, rings and light
// ge:keywords render water sheet simulation fft torus window walls rings rain caustics net pool
// ge:keywords create_water_sheets place_water_sheets encode_water_sheets warm-up reflection
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/water_plan.hpp"

namespace ge::render {

struct Water;

inline constexpr int kWaterSheets = 4;         // levels with a field of their own a frame
inline constexpr uint32_t kSheetTexels = 256;  // a scale's texels a side
inline constexpr double kSheetFine = 0.04;     // m: the fine scale's texel (10.24 m across)
inline constexpr double kSheetWide = 0.18;     // m: the wide one's in a pool (46.08 m)
inline constexpr double kSheetWidest = 0.72;   // m: on open water (184 m)
inline constexpr double kSheetRipple[2] = {0.012, 0.0193};  // m: the ripple tiles' texels
inline constexpr uint32_t kSheetLayers = 7;   // its pictures (wgsl/water_sheet_types.wgsl)
inline constexpr uint32_t kSheetMips = 7;     // their mips: 256 down to 4
inline constexpr int kSheetRings = 48;        // rings set off a step
inline constexpr int kSheetSteps = 12;        // steps a frame, at most (a cut's)
inline constexpr double kSheetStep = 0.1;     // s: the longest step
inline constexpr double kSheetRound = 256;    // s: the sea's clock goes round in it
inline constexpr uint32_t kPlanTexels = 256;  // the walls' map's texels a side
inline constexpr double kPlanTexel = 0.16;    // m: its texel in a pool (40.96 m across)
inline constexpr int kPlanWalls = 4096;       // the pieces it holds, at most

// One step's uniform (wgsl/water_sheet_types.wgsl's `SheetStep`).
struct SheetStep {
  float window[4], clock[4], was[4], loss[4], plan[4], rain[4], sea[4], wind[4], ripple[4];
  float light[4], lens[12][4], info[4];
  struct Ring {
    float at[4], more[4], lean[4];
  } rings[kSheetRings];
};

// A ring waiting to be set off: when, and as the shader takes it (its age filled in a step).
struct SheetRing {
  double t0 = 0;
  SheetStep::Ring gpu{};
};

struct WaterSheet {
  std::vector<int> bodies;  // whose water it is (indices into Water::bodies); empty: free
  double level = 0;
  double centre[2] = {0, 0}, was[2] = {0, 0};  // the window's, now and a frame ago
  double time = -1e300;                        // the water's clock it stands at
  double wide = kSheetWide;       // m: its wide scale's texel, by how far its water goes
  double rain = 0;                // mm/h its pictures were made in
  bool fresh = true;              // laid anew this frame
  int steps = 0;                  // this frame's
  bool shown = false;             // this frame's: some body of it may be seen
  bool net = false;               // this frame's: its light is thrown
  double net_time = -1e300;       // the clock its light was last thrown at
  double stirred = -1e300;        // the clock a ring was last set off at
  float sea[8] = {};              // what the sea at rest was laid for (SheetStep::sea and wind)
  std::array<bool, 12> slices{};  // of the net: which are thrown (water_net.wgsl)
  float key[4] = {};              // the key light's way down through the water, its softness
  std::vector<uint64_t> given;    // the rings already set off (their keys, sorted)
  std::vector<SheetRing> waiting;
  WaterPlan walls;
  uint64_t walls_key = 0;  // the bodies' shapes `walls` is of
  double plan_corner[2] = {0, 0};
  double plan_texel = kPlanTexel;
  bool plan_whole = true;   // it holds every wall: past it is no water
  bool plan_dirty = false;  // baked again this frame
  wgpu::Buffer work, pieces;
  std::array<wgpu::Buffer, kSheetSteps> uniforms;
  wgpu::Texture plan;
  std::array<wgpu::BindGroup, kSheetSteps> step_groups;
  wgpu::BindGroup out_group, throw_group, gather_group, plan_group;
  std::array<wgpu::BindGroup, 4> mip_groups;  // the slopes' first halvings and last, the net's
};

struct WaterSheets {
  const gpu::PipelineSet* pipelines = nullptr;
  wgpu::BindGroupLayout step_layout, out_layout, throw_layout, gather_layout, mip_layout,
      plan_layout;
  uint32_t p_walls = 0, p_waves = 0, p_rows = 0, p_sea = 0, p_out = 0, p_clear = 0, p_throw = 0,
           p_gather = 0, p_mip = 0, p_plan = 0;
  wgpu::Texture pictures;  // kWaterSheets x kSheetLayers layers
  wgpu::TextureView view;  // all of it, as the surface reads it
  wgpu::Sampler sampler;   // repeating, trilinear, anisotropic
  wgpu::Buffer landed;     // the net's counters
  std::array<WaterSheet, kWaterSheets> at;
};

void create_water_sheets(gpu::Device& device, gpu::PipelineSet& pipelines, WaterSheets& sheets);
// This frame's sheets: the levels nearest the eye that may be seen (the eye's own body's,
// `eye_in`, first), their windows, their steps up to `view.time_s`, and what each body reads
// of them (`WaterGpuBody::sheet` on). After `Water::Slot::seen` is known.
void place_water_sheets(gpu::Device& device, Water& water, const FrameView& view, int eye_in);
// "water.sheet": the steps placed, the pictures and their light.
void encode_water_sheets(const Water& water, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder);

// MEASURING ONLY, never merged: GE_WATER_CUT leaves parts of the water out, a bit each: 1 the net
// never thrown again, 2 its heights never, 4 the sheet frozen, 8 no dapples, 16 flat vertices, 32
// the steps submitted before the frame.
int water_cut();
void submit_water_sheets(gpu::Device& device, const Water& water);

}  // namespace ge::render
