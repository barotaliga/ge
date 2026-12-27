// THE SHADE ON THE GROUND UNDER A FIGURE in the living light: the light a body keeps off the floor
// it stands on, soft and shaped as the body is, darkest by its soles. Each figure near the eye is
// drawn once more into the relight's shade atlas, seen straight from below, into a small tile its
// lamps leave free (as one more RelightPair, so the models' and the things' shades draw it without
// knowing); the pass over the picture then darkens only the ground round him, by how much of the
// sky over each point his lowest surface there takes. It fades by itself as he leaves the ground,
// follows stairs, and costs only the pixels round the figures: no pass over the whole picture.
//
// It is only the light from all round that it holds back. A lamp, a torch, a rocket or a gun's
// flash lights the floor from the side and washes it out, less where the figure stands before that
// light.
//
// ge:summary The soft shade on the ground under each figure in the living light, off its own shape
// ge:keywords ground-shade contact-shadow r_ao r_living figure feet ambient-occlusion shade-atlas
// ge:keywords moving-light rocket flash plan_ground_shades
// ge:keywords prepare_ground_shades draw_ground_shades soft-shadow
// ge:skill brush render
// ge:test tests/brush_ground_shades_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/relight.hpp"

namespace ge::brush::app {

// At most this many figures a frame, the nearest; their tiles' side, four to a lamp's.
inline constexpr uint32_t kGroundShades = 16;
inline constexpr uint32_t kGroundTile = render::kRelightShadeTile / 2;

struct GroundShadeSettings {
  float strength = 0;  // the share of the light the closest ground loses; 0: none, and no tile
  float reach_m = 0.8f;
};

// A figure's shade, as the shader reads it.
struct GroundShade {
  float at[4];    // the middle of its round (engine metres) and the round
  float tile[4];  // its tile's corner and side in the atlas (0..1), and how much of the shade shows
  // Its lowest point over the round's middle, m; its number in the lights' figures (-1: its light
  // is not known); the moving lights within its round, a bit each (Relight::guest); one spare.
  float foot[4];
};

// The shades of `figures` (the numbers from `first` on in the lights' pairs; `feet`: the height of
// each one's lowest point), the nearest to the frame's eye that it sees: for each, one more pair in
// `pairs` that looks at it from below into a tile no lamp's pair fills, while there is room for a
// pair and a tile. `moving`: what moves and gives light.
void plan_ground_shades(std::span<const render::RelightFigure> figures, std::span<const float> feet,
                        uint32_t first, const render::FrameUniforms& frame,
                        const GroundShadeSettings& settings,
                        std::span<const render::RelightGuest> moving,
                        std::vector<render::RelightPair>& pairs, std::vector<GroundShade>& shades);

struct GroundShades {
  bool made = false;
  uint32_t pipeline = gpu::PipelineSet::kNone;
  wgpu::BindGroupLayout layout;
  wgpu::Buffer list;
  wgpu::BindGroup group;
  wgpu::TextureView atlas, depth;  // what `group` reads
  // This frame's.
  std::vector<GroundShade> shades;
};

void create_ground_shades(gpu::Device& device, gpu::PipelineSet& pipelines,
                          const render::Relight& relight, GroundShades& ground);
// After prepare_bsp_living, which chose the lamps' pairs, and before the models' and the things'
// shades are prepared, which draw what the pairs name. `depth`: the frame's.
void prepare_ground_shades(gpu::Device& device, GroundShades& ground, render::Relight& relight,
                           std::span<const render::RelightFigure> figures,
                           std::span<const float> feet, uint32_t first,
                           const render::FrameUniforms& frame, const wgpu::TextureView& depth,
                           const GroundShadeSettings& settings);
// Over the ground as drawn, in a pass that shares its loads and stores.
void draw_ground_shades(const GroundShades& ground, const render::Relight& relight,
                        const gpu::PipelineSet& pipelines, render::OverPass& over,
                        const render::FrameGroup& frame);

}  // namespace ge::brush::app
