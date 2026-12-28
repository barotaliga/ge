// A mesh's material with its surface's pictures (material_surface.hpp).
//
// ge:summary A scene's material given its normals, roughness, metal and occlusion as pictures
// ge:keywords material surface wear_surface wears_surfaces wear_glow pack_material_maps
// ge:keywords occlusion-alpha
// ge:skill brush render
// ge:test tests/brush_material_surface_test.cpp
#include "brush/app/material_surface.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace ge::brush::app {

namespace {

constexpr size_t kTexel = 4;

// The occlusion of the packed pictures' colour layer put in the alpha of `shown`, on every level
// the two have at one size; open (255) on any other.
void keep_occlusion(const render::MaterialMaps& maps, ScenePicture& shown) {
  for (size_t at = 0; at < shown.levels.size(); ++at) {
    const uint32_t w = std::max(shown.width >> at, 1u), h = std::max(shown.height >> at, 1u);
    std::vector<uint8_t>& texels = shown.levels[at];
    for (size_t i = kTexel - 1; i < texels.size(); i += kTexel) texels[i] = 255;
    for (size_t k = 0; k < maps.levels.size(); ++k) {
      if (std::max(maps.width >> k, 1u) != w || std::max(maps.height >> k, 1u) != h) continue;
      for (size_t i = kTexel - 1; i < texels.size(); i += kTexel) texels[i] = maps.levels[k][i];
      break;
    }
  }
}

// The picture the first stage of `m` shows when it is one of its own and hides what is behind it;
// none otherwise.
std::optional<uint32_t> own_solid_picture(const MaterialScene& scene, const SceneMaterial& m) {
  if (m.material.stages.empty() || m.pictures.empty() || m.pictures[0][0].size() != 1) return {};
  const Stage& stage = m.material.stages[0];
  const uint32_t shown = m.pictures[0][0][0];
  const bool opaque = (stage.src == Factor::unset || stage.src == Factor::one) &&
                      (stage.dst == Factor::unset || stage.dst == Factor::zero) &&
                      stage.alpha_test == AlphaTest::none;
  const bool own = shown != kRunLightmap && shown >= scene.first_lightmap;
  if (!opaque || !own || m.material.combine != Combine::none) return {};
  return shown;
}

// How many layers of the scene's stages show picture `at`.
size_t layers_showing(const MaterialScene& scene, uint32_t at) {
  size_t out = 0;
  for (const SceneMaterial& m : scene.materials)
    for (const auto& stage : m.pictures)
      for (const std::vector<uint32_t>& layer : stage) out += size_t(std::ranges::count(layer, at));
  return out;
}

}  // namespace

bool wear_surface(MaterialScene& scene, uint32_t row, const render::MaterialPictures& pictures) {
  if (row >= scene.materials.size()) return false;
  SceneMaterial& m = scene.materials[row];
  if (m.surface >= 0) return true;
  const std::optional<uint32_t> found = own_solid_picture(scene, m);
  if (!found) return false;
  uint32_t shown = *found;
  const render::MaterialMaps maps = render::pack_material_maps(pictures);
  if (maps.levels.empty() || maps.layers < 2) return false;

  if (layers_showing(scene, shown) > 1) {
    ScenePicture apart = scene.pictures[shown];
    shown = m.pictures[0][0][0] = uint32_t(scene.pictures.size());
    scene.pictures.push_back(std::move(apart));
  }
  keep_occlusion(maps, scene.pictures[shown]);
  ScenePicture made;
  made.name = scene.pictures[shown].name + "#surface";  // no file's: it is found by this row alone
  made.width = maps.width;
  made.height = maps.height;
  made.mipmaps = true;
  made.clamp = scene.pictures[shown].clamp;
  for (size_t k = 0; k < maps.levels.size(); ++k) {
    const size_t size =
        size_t(std::max(maps.width >> k, 1u)) * std::max(maps.height >> k, 1u) * kTexel;
    const auto from = maps.levels[k].begin() + ptrdiff_t(size);
    made.levels.emplace_back(from, from + ptrdiff_t(size));
  }
  m.surface = int32_t(scene.pictures.size());
  scene.pictures.push_back(std::move(made));
  return true;
}

bool wear_glow(MaterialScene& scene, uint32_t row, const assets::Image& glow) {
  if (row >= scene.materials.size() || glow.rgba.empty()) return false;
  SceneMaterial& m = scene.materials[row];
  const std::optional<uint32_t> shown = own_solid_picture(scene, m);
  if (!shown) return false;
  const Stage& first = m.material.stages[0];
  Stage stage;
  stage.layers[0] = first.layers[0];
  stage.src = stage.dst = Factor::one;
  stage.depth_write = false;
  stage.colour = ColourFrom::identity_lighting;  // its own colours in the brightened frame
  const Picture& laid = first.layers[0].frames[0];
  ScenePicture made = prepare_picture(glow, laid.mipmaps, false, scene.look);
  made.name = scene.pictures[*shown].name + "#glow";
  made.clamp = scene.pictures[*shown].clamp;
  stage.layers[0].frames[0].name = made.name;
  const int at = m.material.drawn();
  m.material.stages.insert(m.material.stages.begin() + at, std::move(stage));
  ++m.material.passes;
  m.pictures.insert(m.pictures.begin() + at, {std::vector{uint32_t(scene.pictures.size())}, {}});
  scene.pictures.push_back(std::move(made));
  return true;
}

bool wears_surfaces(const MaterialScene& scene) {
  return std::ranges::any_of(scene.materials,
                             [](const SceneMaterial& m) { return m.surface >= 0; });
}

}  // namespace ge::brush::app
