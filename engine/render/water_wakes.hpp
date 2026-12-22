// THE WAKES' MAPS (render/water.hpp's `Water`; docs/water.md § Wakes): the rings a body's wake is
// made of, handed in by the game (`set_water_wakes`, declared in render/water.hpp) and summed once
// a frame into a map of the body's own, which every pixel and vertex of its surface reads. Steps
// of render/water.cpp's create, prepare and encode; nothing else calls them.
//
// ge:summary The water pass's wake maps: each body's rings baked once a frame round the eye
// ge:keywords render water wake rings map bake churn crater water-wakes set_water_wakes
// ge:skill render water
// ge:test tests/render_water_test.cpp
#pragma once

#include <cstdint>

#include "render/water.hpp"

namespace ge::render {

// The texels of one level of a map laid round (`x`, `z`), its texels `texel` m, that a body's box
// (x0, z0, x1, z1) is read through: from the first, how many (0: the level lies off the box).
struct WakeTexels {
  uint32_t x = 0, y = 0, cols = 0, rows = 0;
};
WakeTexels wake_texels(double x, double z, double texel, const float box[4]);

// The maps' texture and the bake's pipeline.
void create_wake_maps(gpu::Device& device, gpu::PipelineSet& pipelines, Water& water);
// A new body's bake over its rings (`Slot::rings` made).
void bind_wake_map(gpu::Device& device, const Water& water, Water::Slot& slot);
// This frame's maps: the kWaterWakeMaps bodies with rings nearest the eye (the one the eye is in,
// `eye_in`, first) that may be seen, `Slot::seen` or from under their level.
void place_wake_maps(gpu::Device& device, Water& water, const FrameView& view, int eye_in);
// "water.wakes": the maps placed, baked.
void encode_wake_maps(const Water& water, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder);

}  // namespace ge::render
