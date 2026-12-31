// WHAT QUAKE III ARENA'S DRAWERS READ AT THE WORLD'S READ, the same way each: a model with the
// materials its surfaces are drawn with (`Q3Thing`), a material by its name, and how much room
// a frame must hold for a model at its largest (`Q3ThingSize`). Shared by the things' drawer
// (q3_things.hpp) and the effects' (q3_effect_meshes.hpp).
//
// ge:summary A Quake III model read with its materials, a material by name, a frame's room for it
// ge:keywords q3 q3-thing q3_read_thing q3_burning_rocket q3_material_of q3_size_of
// ge:keywords mesh-room entity-material
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

#include "bsp/app/material_scene.hpp"
#include "morph/model.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"

namespace shooters_edge::client {

struct Q3Thing {
  ge::classic::content::Q3Model model;
  ge::classic::app::Q3ModelLook look;
};

// Meshes, vertices and indices: what a frame's buffers are asked to hold.
struct Q3ThingSize {
  uint32_t meshes = 0, vertices = 0, indices = 0;
  Q3ThingSize& operator+=(const Q3ThingSize& o) {
    meshes += o.meshes;
    vertices += o.vertices;
    indices += o.indices;
    return *this;
  }
  Q3ThingSize times(uint32_t n) const { return {meshes * n, vertices * n, indices * n}; }
  Q3ThingSize larger(const Q3ThingSize& o) const {
    return {std::max(meshes, o.meshes), std::max(vertices, o.vertices),
            std::max(indices, o.indices)};
  }
};

// The most `model` comes to at any level of detail.
inline Q3ThingSize q3_size_of(const ge::classic::content::Q3Model& model) {
  Q3ThingSize s;
  for (const ge::morph::Model& level : model.levels) {
    s = s.larger(
        {uint32_t(level.surfaces.size()), level.vertex_count(), uint32_t(level.indices.size())});
  }
  return s;
}

// `name`'s model with its materials joined to the read's scene; false: no such file.
inline bool q3_read_thing(const ThingsRead& r, const std::string& name, Q3Thing& out) {
  std::string why;
  if (name.empty() || !ge::classic::content::open_q3_model(*r.files, name, out.model, why)) {
    return false;
  }
  out.look = ge::classic::app::q3_model_look(*r.scene, *r.book, *r.pictures, out.model, nullptr);
  return true;
}

// The game's rocket as the shared motor flame burns behind it (r_trails). The file draws its fire
// as two pictures behind the body, a star and a cone, which the flame takes the place of: left out.
// Its body starts at its origin and is two thirds as long as the other games', so the flame, which
// burns at a nozzle twelve units behind a rocket's middle, stood off it: drawn as long as theirs,
// about its middle.
bool q3_burning_rocket(const ThingsRead& r, Q3Thing& out);
// Its body so stood in `model`, every vertex; false where the file's body is no rocket's length.
bool q3_stand_rocket(ge::classic::content::Q3Model& model);

// The row of the read's scene a mesh is drawn with by `name`'s material.
inline int32_t q3_material_of(const ThingsRead& r, std::string_view name) {
  return int32_t(ge::bsp::app::add_entity_material(*r.scene, *r.book, *r.pictures, name));
}

}  // namespace shooters_edge::client
