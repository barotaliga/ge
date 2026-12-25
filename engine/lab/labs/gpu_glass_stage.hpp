// THE WINDOWS LAB'S STAGE: a relight_scene::World on a GPU device of its own, its glass faces
// planned as panes (glass/plan.hpp), their pictures read (glass/picture.hpp) and drawn over it by
// render/glass.hpp, the kept rooms drawn off the same walls.
//
// ge:summary The windows lab's stage: a world's walls, its panes planned and drawn, read back
// ge:keywords lab glass window stage create_glass_stage draw_glass_stage panes_of
// ge:skill render labs
#pragma once

#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/raster.hpp"
#include "relight_scene.hpp"
#include "render/bloom.hpp"
#include "render/frame.hpp"
#include "render/glass.hpp"
#include "render/portal_water.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"

namespace ge::lab::glass_stage {

struct Skin {
  wgpu::BindGroup group;
  wgpu::Buffer vertices, stuff;
  uint32_t count = 0;
};

struct Stage {
  gpu::PipelineSet pipelines;
  render::FrameTargets targets;
  wgpu::Buffer uniforms, block;
  wgpu::BindGroupLayout frame_layout, lab_layout, skin_layout;
  render::FrameGroup frame, face_frame[6], mirror_frame;
  wgpu::BindGroup lab_group, post_group;
  render::Sky sky;
  render::Post post;
  render::Bloom bloom;
  render::FrameRecorder rec;
  render::Glass glass;
  render::PortalWater portals;
  std::vector<Skin> skins, figures;
  gpu::Target out;
  uint32_t p_world = 0, p_face = 0;
  double time = 1;
};

struct Shot {
  double eye[3] = {0, 0, 0};
  double heading = 0, pitch = 0, fov_y = 1.1;
  float bright = 1;
  bool glass = true, figures = false;
  bool own = false;                        // the figure is the eye's own: only the mirror shows it
  std::vector<render::PortalBody> bodies;  // whom the portals' water meets
  std::vector<render::GlassLamp> lamps;
};

// The world's glass and painted windows as faces, and each picture they wear read as glass.
glass::Plan panes_of(const relight_scene::World& world, std::vector<glass::Picture>& pictures);

// `shape`: the level handed to the panes too, so their mirrored rays need no search.
bool create_glass_stage(gpu::Device& device, Stage& stage, const relight_scene::World& world,
                        const glass::Plan& plan, const std::vector<glass::Picture>& pictures,
                        const render::GlassSettings& settings, uint32_t width, uint32_t height,
                        const relight_scene::World& figure = {}, bool shape = true);
// The figure stands `by` (m) from where it was set down.
void move_figures(gpu::Device& device, const Stage& stage, const double by[3]);
// One frame; the picture read back when `read`.
Picture draw_glass_stage(gpu::Device& device, Stage& stage, const Shot& shot, bool read);

}  // namespace ge::lab::glass_stage
