// THE LIVING LIGHT ON A GAME'S OWN MESHES (render/relight.hpp, relight/body.hpp): a draw played
// over another frame (material_over.hpp) lights the meshes a game hands over as figures of the
// living light, by the lamps that reach them and the room round them, where their materials ask for
// the light grid's light (ColourFrom::diffuse_light). What a material adds of its own (a glow, a
// shell, a badge at full strength) stays as it is, and so does a mesh that is no figure.
//
// A load: `add_material_living` once the draw and the living light are made, `pipelines.finish`
// after it. A frame: `MaterialView::figures` says which figure each mesh is.
//
// ge:summary A game's own figures, items and held guns lit by the living light, at the pixel
// ge:keywords material living-light figure item held-gun add_material_living takes_grid_light
// ge:keywords relight r_living diffuse-light
// ge:skill brush render
// ge:test tests/brush_material_living_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <tuple>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"

namespace ge::render {
struct Relight;
}

namespace ge::brush::app {

struct MaterialDraw;
struct SceneMaterial;

// The pipelines of those stages, by the state of the plain one each stands in for.
struct MaterialLiving {
  std::map<std::tuple<uint8_t, uint8_t, bool, uint8_t, uint8_t, bool>, uint32_t> pipelines;
  const render::Relight* light = nullptr;  // null: none made, every mesh keeps its own light
  wgpu::BindGroupLayout none_layout;       // the group between: a material binds none there
  wgpu::BindGroup none_group;
};

// Whether a mesh of `material` takes the light grid's light: one of its stages asks for it.
bool takes_grid_light(const SceneMaterial& material);

// Makes them for every material `draw` (made over another frame) may draw a mesh by, lit by
// `light`, which must outlive the draw. Made already for the same light: nothing.
void add_material_living(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialDraw& draw,
                         const render::Relight& light);

}  // namespace ge::brush::app
