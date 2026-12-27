// The pipelines of a game's own meshes under the living light (material_living.hpp).
//
// ge:summary Defines add_material_living: the lit stages' pipelines with the living light's group
// ge:keywords material living-light add_material_living takes_grid_light pipelines
// ge:skill brush render
// ge:test tests/brush_material_living_test.cpp
#include "brush/app/material_living.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

#include "brush/app/material_draw_internal.hpp"
#include "brush/app/material_surface.hpp"
#include "render/relight.hpp"

namespace ge::brush::app {

using namespace detail::material_draw;

bool takes_grid_light(const SceneMaterial& material) {
  const Material& m = material.material;
  return std::any_of(m.stages.begin(), m.stages.begin() + m.drawn(),
                     [](const Stage& s) { return s.colour == ColourFrom::diffuse_light; });
}

void add_material_living(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialDraw& d,
                         const r::Relight& light) {
  MaterialLiving& living = d.living;
  if (!d.over || living.light == &light) return;
  living.pipelines.clear();
  living.light = &light;
  living.none_layout = r::make_layout(device, "material.none", {}, wgpu::ShaderStage::Fragment);
  living.none_group = r::make_group(device, "material.none", living.none_layout, {});
  std::vector<std::string_view> features = {"living"};
  if (wears_surfaces(*d.scene)) features.push_back("surface");
  static constexpr std::array<std::string_view, 2> kEntries = {"vs_main", "fs_main"};
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material, {features, kEntries}, "material");
  const wgpu::PipelineLayout layout = r::make_pipeline_layout(
      device, "material.living", {d.frame_layout, d.pair_layout, living.none_layout, light.layout});
  for (const SceneMaterial& m : d.scene->materials) {
    if (m.material.sky) continue;  // no mesh is drawn by a sky's
    for (int s = 0; s < m.material.drawn(); ++s) {
      const Stage& stage = m.material.stages[size_t(s)];
      if (stage.colour != ColourFrom::diffuse_light) continue;
      StagePart parts[kStageParts];
      const int count = stage_parts(true, m.material, stage, parts, true);
      for (int p = 0; p < count; ++p) {
        // And as a mirror draws it, where the plain one is made for that.
        for (const MaterialDraw::State& one : {parts[p].state, flipped(parts[p].state)}) {
          if (!d.pipelines.contains(one) || living.pipelines.contains(one)) continue;
          living.pipelines.emplace(
              one, add_pipeline(device, pipelines, d, {module, layout, "material.living."}, one));
        }
      }
    }
  }
}

}  // namespace ge::brush::app
