// THE MODELS IN A POOL'S MIRROR (bsp_views.hpp): the planar mirror is the map alone, so a lamp on
// the wall, a player on the bank or an item over the floor would be missing from the water under
// it. They are drawn into it here.
//
// A mirror turns every triangle's front to its back, and the engine's models leave their backs out.
// So they are drawn as a pane of glass mirrors them (render/glass.hpp's GlassMirror: the eye's
// image with left for right as well, which turns the fronts to the front again), over a cleared
// picture of the mirror's size, and laid into the mirror the right way round by their depth
// (water_figures.wgsl). One picture serves every pool of a frame, one after the other. Only for an
// eye over the water: from under it the surface mirrors what is in the pool.
//
//   prepare_water_figures   after the views are prepared: each pool's block, on where it is seen
//   (the caller draws its models into `into(figures)` with `figures.at[k].frame`)
//   lay_water_figures       that picture into the pool's mirror
//
// ge:summary The models drawn into a pool's planar mirror: lamps, players and items in the water
// ge:keywords water-figures planar-mirror water-reflection models lamps players items pool
// ge:keywords create_water_figures prepare_water_figures lay_water_figures figure_targets
// ge:skill brush render water
// ge:test tests/brush_water_figures_test.cpp
#pragma once

#include <array>
#include <span>

#include "brush/app/bsp_views.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/glass.hpp"
#include "render/sky.hpp"
#include "render/view.hpp"
#include "render/water_views.hpp"

namespace ge::brush::app {

struct WaterFigures {
  struct Pool {
    render::GlassMirror mirror;  // its block and, while `on`, the shared picture's views
    render::FrameGroup frame;    // group 0 over that block
  };
  std::array<Pool, render::kWaterViewSets> at;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;  // over the picture
  uint32_t pipeline = 0, fires = 0;
  uint32_t width = 0, height = 0;  // the picture's
  render::FrameTargets picture;
};

void create_water_figures(gpu::Device& device, gpu::PipelineSet& pipelines, WaterFigures& figures,
                          const wgpu::BindGroupLayout& frame, const render::Sky& sky);
// Each pool's block for this frame off `main`, the frame's own seen by `view`: on where `views` has
// a mirror up for an eye over it, and none when not `wanted`. Returns how many are on.
int prepare_water_figures(gpu::Device& device, WaterFigures& figures,
                          std::span<const BspViews> views, const render::FrameView& view,
                          const render::FrameUniforms& main, bool wanted);
// The block of the eye's image in the level `level` m, left for right (render/glass.hpp).
void turn_to_water(render::FrameUniforms& block, const render::FrameView& view, double level,
                   render::GlassMirror& mirror);
// The picture into the mirror of `views`, which is pool `pool`'s: a pass counted as part `part` of
// `parts` of `name`. What shines in it goes in brighter than the screen shows it (the shader's
// kShineMore), or a lamp's image in water seen from above would be too faint to see.
void lay_water_figures(const WaterFigures& figures, size_t pool, const BspViews& views,
                       const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, std::string_view name, int part, int parts);
// The flames of a pool: drawn over nothing into `fire_targets` (the shared picture again, after the
// models are laid in, over the mirror's own depth), then added to the mirror by lay_water_fires.
render::FrameTargets fire_targets(const WaterFigures& figures, const BspViews& views);
void lay_water_fires(const WaterFigures& figures, size_t pool, const BspViews& views,
                     const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, std::string_view name, int part, int parts);

}  // namespace ge::brush::app
