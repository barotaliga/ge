// BEHIND A MAP'S OWN SKY (the modern look): what the sky's pixels hold before the map's materials
// play their sky over them (material_over.hpp).
//
// - THE SKY SCENE (distance_fog.hpp's `SkyScene`: a small model of the far land somewhere in the
//   map): the map drawn from the scene's own eye, turned as the frame's is, in the scene's own
//   fog (a `BspPortal`, bsp_views.hpp), the faces its eye can see alone (`BspShare`), the map's
//   materials played over it as over the frame, its sky with them (`encode_over_scene`), and the
//   whole shown where the frame has no surface. The frame plays no sky of its own then.
//   Where the map stands under the ENGINE'S sky (`SkyBehindRoom::engine_sky`) that sky is drawn in
//   the scene's picture instead, past its far land and in the scene's fog, and the frame draws
//   none: `encode_sky_behind` then writes the sky's motion too, which that pass would have.
// - THE FOG: under a flat fog that hides some of the sky (all of it under a linear one) a view's
//   empty pixels start as the fog's colour by that share. A sky whose layers only add light gives
//   way to the fog, and would leave them black.
//
// Each frame: `prepare_sky_behind` after the map's own preparing and before `prepare_over`, which
// takes `sky_scene_frame`; `encode_sky_scene` then `encode_over_scene` before the map's passes;
// `encode_sky_behind` after them and before `encode_over`.
//
// A map with no scene and no such fog encodes nothing and keeps no picture.
//
// ge:summary The modern look's far land behind a map's own sky, and the fog's colour there
// ge:keywords sky-behind sky-scene far-land skybox-view sky-portal flat-fog own-sky modern-look
// ge:keywords create_sky_behind prepare_sky_behind encode_sky_scene encode_sky_behind
// ge:skill brush render
#pragma once

#include <cstdint>
#include <memory>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/app/distance_fog.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/sky.hpp"

namespace ge::brush::app {

struct SkyBehind {
  std::unique_ptr<BspPortal> scene;  // made by the first frame that has one
  BspShare share;                    // what of the map its view draws
  wgpu::BindGroupLayout layout;      // group 1
  // The frame's own fill, and the scene view's.
  wgpu::Buffer uniform, scene_uniform;
  wgpu::Texture no_colour, no_depth;  // a texel each, bound where no scene is read
  wgpu::BindGroup empty, scene_empty, group;
  uint32_t pipeline = gpu::PipelineSet::kNone;
  uint32_t moving = gpu::PipelineSet::kNone;  // the same with the sky's motion
  // This frame's.
  bool draws = false;         // the pixels are filled
  bool shows = false;         // from the scene's view
  bool scene_fogged = false;  // whose own empty pixels are filled first
  bool engine_sky = false;    // or hold the engine's sky
};

void create_sky_behind(gpu::Device& device, gpu::PipelineSet& pipelines, SkyBehind& behind);

// What a frame needs of the renderer to draw the scene.
struct SkyBehindRoom {
  const wgpu::BindGroupLayout& layout;  // group 0's whole layout
  const render::Sky& sky;
  const BspDraw& bsp;
  uint32_t width = 0, height = 0;  // the render's
  bool engine_sky = false;         // the map stands under `sky`, not its own
};

// This frame's, from its own block: the scene of `fog` (null: none) where `sky_shown`, and the
// fog's colour. `brightening` as `flat_distance_fog` takes it; `clouds_away` how far off the
// scene's clouds hang (material_draw.hpp's `clouds_away` from the scene's eye).
void prepare_sky_behind(gpu::Device& device, SkyBehind& behind, const SkyBehindRoom& room,
                        const render::FrameUniforms& frame, const FrameFog* fog, float brightening,
                        bool sky_shown, float clouds_away = 0);

// "bsp.portal", again: the scene into its own picture, then "sky", `sky` past it where the map
// stands under the engine's; nothing when the frame has none.
void encode_sky_scene(const BspDraw& draw, const SkyBehind& behind, const render::Sky& sky,
                      const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const render::FrameGroup& frame);
// Whether this frame's engine sky is drawn in the scene's picture: the frame's own pass draws none.
bool sky_in_scene(const SkyBehind& behind);
// The scene view's block, null when this frame has none.
const render::FrameUniforms* sky_scene_frame(const SkyBehind& behind);
// "sky.behind": the frame's empty pixels filled; nothing when there is nothing to put there.
void encode_sky_behind(const SkyBehind& behind, const gpu::PipelineSet& pipelines,
                       render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const render::FrameTargets& targets, const render::FrameGroup& frame);

}  // namespace ge::brush::app
