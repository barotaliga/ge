// THE LIVING-LIGHT LABS' STAGE: a relight_scene::World on a GPU device of its own, drawn through
// the frame's targets and the post pass and read back as a picture. The faces are lit live by the
// field (render/relight.hpp) or, to compare, by the lightmap the world came with.
//
// ge:summary The living-light labs' stage: a world's faces lit live, drawn and read back
// ge:keywords lab relight living-fog stage create_stage draw_stage lightmap-compare guest
// ge:keywords figure film
// ge:skill render labs
#pragma once

#include <span>
#include <string>
#include <vector>

#include "bake/dome.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/raster.hpp"
#include "relight/pool.hpp"
#include "relight_scene.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "render/liquid.hpp"
#include "render/living_fog.hpp"
#include "render/morph.hpp"
#include "render/morph_living.hpp"
#include "render/post.hpp"
#include "render/relight.hpp"
#include "render/sky.hpp"
#include "render/trace.hpp"
#include "render/viewmodel.hpp"
#include "render/water.hpp"

namespace ge::lab::relight_stage {

enum class Show : uint8_t { picture, light, old_picture, old_light };

struct Skin {
  wgpu::BindGroup group;
  wgpu::Buffer block;
  wgpu::Buffer vertices;
  uint32_t count = 0;
  bool sky = false;
};

// Someone or something stood in the world: a model of the stage's.
struct Figure {
  uint32_t model = 0, pose = 0;
  double at[3] = {0, 0, 0};  // the model's origin
  double turn = 0;           // about the upright, rad
  uint32_t next = 0;         // the pose it is on its way to, and how far
  float blend = 0;
  render::MorphWarp warp = {};  // appearing (render/assemble.hpp)
};

// A pool laid in the world: a box of a liquid with its own grid of light (relight/pool.hpp).
struct Pool {
  double box[4] = {0, 0, 0, 0};  // x0, z0, x1, z1, m
  double level = 0;
  std::string liquid;  // a liquid look's name (render/liquid.hpp); empty: water
  relight::PoolLight light;
  int body = 0;                       // in `water` or `liquids`
  double ms_build = 0, ms_light = 0;  // the grid worked out, and lit for the last frame
};

struct Stage {
  gpu::PipelineSet pipelines;
  render::FrameTargets targets;
  wgpu::Buffer uniforms, block;
  render::FrameUniforms staged{};
  wgpu::BindGroupLayout frame_layout, lab_layout, skin_layout;
  render::FrameGroup frame;
  wgpu::BindGroup lab_group, post_group;
  render::Sky sky;
  render::Post post;
  render::Bloom bloom;
  render::FrameRecorder rec;
  render::Relight relight;
  render::TraceScene trace;
  std::vector<Skin> skins;
  bake::Bvh tree;  // the world's, for the figures' light
  std::vector<render::MorphModel> models;
  render::Morph morph;
  render::MorphLiving living;
  // THE HELD WEAPONS, when there are any (set before create_stage).
  std::vector<viewmodel::HeldModel> weapons;
  render::HeldModels held;
  gpu::Target out;
  uint32_t p_world = 0, p_sky_faces = 0;
  wgpu::TextureView sky_faces;  // the sky faces' depth alone, so they hide what is behind them
  // THE LIVING FOG, made when `foggy` (set before create_stage); `air` is the world's
  // (relight/air.hpp), given to it with the field.
  bool foggy = false;
  bool clouded = false;  // the clouds of Shot::under drawn too (set before create_stage)
  render::CloudPass clouds;
  relight::AirField air;
  render::Fog fog;
  render::LivingFog living_fog;
  render::FrameHistory history;
  // THE POOLS, made when there are any (set before create_stage: a box, a level and a liquid each).
  std::vector<Pool> pools;
  render::Water water;
  render::Liquids liquids;
  uint64_t number = 0;
};

struct Shot {
  double eye[3] = {0, 0, 0};
  double heading = 0, pitch = 0, fov_y = 1.15;
  Show show = Show::picture;
  float bump = 1, bright = 1, dark = 0;
  float lamps = 1;  // every lamp at this times its level
  double time = 0;  // the lamps' styles
  double sway = 0;  // every still lamp's flame this far along +x, m
  std::vector<bake::Light> guests;
  std::vector<Figure> figures;
  std::vector<render::RelightDoor> doors;
  std::vector<render::HeldDraw> held;  // a stage's with weapons
  int pool = -1;                       // the stage's pool drawn (-1: none)
  bool pool_living = true;             // lit by its grid; false: by the one grey mean of it
  // A foggy stage's: the fog, and the sky its open faces show (none: each its own mean colour).
  render::FlatFog fog;
  const render::SkyType* sky = nullptr;
  double sky_lift = 1, sun_elevation = 0.5, sun_azimuth = 0;
  // A foggy stage's whole sky in place of the four above: its sun, clouds, night and style; the eye
  // is the shot's. `dome`: that sky's light (render/sky_lamp.hpp), given to a field built with one.
  const render::FrameView* under = nullptr;
  const bake::SkyDome* dome = nullptr;
};

// Somebody 1.8 m tall made of balls, one arm held out before the chest: a figure that shades
// itself; and the same body in brushed metal.
render::MorphModel stand_in();
render::MorphModel in_metal();

bool create_stage(gpu::Device& device, Stage& stage, const relight_scene::World& world,
                  const relight::Field& field, uint32_t width, uint32_t height,
                  std::vector<render::MorphModel> models = {});
// Another field over the same world (another mood).
void set_stage_field(gpu::Device& device, Stage& stage, const relight_scene::World& world,
                     const relight::Field& field);
// One frame; the picture read back when `read`.
Picture draw_stage(gpu::Device& device, Stage& stage, const relight_scene::World& world,
                   const relight::Field& field, const Shot& shot, bool read = true);

}  // namespace ge::lab::relight_stage
