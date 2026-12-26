// THE SHADOWS OF A GAME'S OWN THINGS IN THE LIVING LIGHT: what is drawn as meshes with the map's
// materials (a figure in three parts, an item, a shot) shades the walls from the lamps it stands
// before, as the models of render/morph_living.hpp do. The caller hands each thing to
// prepare_bsp_living as one of its figures and its triangles here; which lamps it casts from is the
// living light's to choose (`Relight::pairs`), and only the things of a pair are sent to the GPU.
//
// ge:summary Shadows in the living light of things given as world triangles, by the relight's pairs
// ge:keywords living-shades r_living figure-shadow caster-triangles relight-pair shade-atlas
// ge:keywords prepare_living_shades encode_living_shades muzzle-flash explosion shadow
// ge:skill brush render
// ge:test tests/brush_living_shades_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/relight.hpp"

namespace ge::brush::app {

// One thing: its number as prepare_relight knows it (RelightPair::figure; under 0 it is none and
// casts nothing) and its triangles' first corner and how many corners.
struct ShadeBody {
  int32_t figure = -1;
  uint32_t first = 0, count = 0;
};

// A body drawn for pair `pair`: its corners in the frame's buffer.
struct ShadeRun {
  uint32_t pair = 0;
  uint32_t first = 0, count = 0;
};

// The runs of `pairs` whose figure is one of `bodies`, in the pairs' order, and in `kept` the
// bodies' corners they read (9 floats a triangle, engine metres), each body once.
void plan_living_shades(std::span<const render::RelightPair> pairs,
                        std::span<const ShadeBody> bodies, std::span<const float> corners,
                        std::vector<ShadeRun>& runs, std::vector<float>& kept);

struct LivingShades {
  bool made = false;
  uint32_t pipeline = gpu::PipelineSet::kNone;
  wgpu::BindGroupLayout layout;
  wgpu::Buffer views, corners;
  wgpu::BindGroup group;
  uint64_t room = 0;  // floats `corners` holds
  // This frame's.
  std::vector<ShadeRun> runs;
  std::vector<float> kept;
};

void create_living_shades(gpu::Device& device, gpu::PipelineSet& pipelines, LivingShades& shades);
// After prepare_bsp_living, which chose the pairs.
void prepare_living_shades(gpu::Device& device, LivingShades& shades,
                           const render::Relight& relight, std::span<const ShadeBody> bodies,
                           std::span<const float> corners);
// The pass `living.things` (none with nothing to draw). `after`: the frame's models are in the
// atlas already (encode_morph_shades drew), so it is not cleared.
void encode_living_shades(const LivingShades& shades, const render::Relight& relight,
                          const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                          wgpu::CommandEncoder& encoder, bool after);

}  // namespace ge::brush::app
