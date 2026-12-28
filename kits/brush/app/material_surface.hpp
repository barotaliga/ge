// A MESH'S MATERIAL WORN AS WHAT IT IS MADE OF, over a frame that keeps light (material_over.hpp):
// a picture with its normals, occlusion, roughness and metalness beside it is lit at every pixel by
// the light grid's light where the mesh stands, its dents standing out and its bare metal shining,
// in place of the one colour a vertex the classic picture gives it.
//
//   const uint32_t row = add_entity_material(scene, book, pictures, name);
//   wear_surface(scene, row, {.colour = &c, .normal = &n, .surface = &s});  // before the draw
//   view.surfaces = true;                                                   // a frame that asks
//
// - THE FIRST STAGE alone is lit so (material_surface.wgsl); the stages after it, a glow's, are
//   played over it as written. With `MaterialView::surfaces` off, in the classic picture, and for a
//   mesh whose vertices the CPU made without saying their light (`PlacedMesh::lit`), it is drawn
//   as its script says.
// - THE LIGHT is the mesh's own (grid_light.hpp's EntityLight): the light from all round and the
//   one way it comes from, so a scene needs nothing new to light it.
//
// - A GLOW (`wear_glow`) is a stage of its own added over them all, as a script's would be, so it
//   shows in every picture and with `surfaces` off.
// - A picture other stages show too (its alpha a shine's mask there) is left whole for them: the
//   first stage gets its own copy.
//
// ge:summary A mesh's material with normals, roughness and metal, lit per pixel by the grid's light
// ge:keywords material surface wear_surface normal-map roughness metalness occlusion per-pixel
// ge:keywords wear_glow luma glow-stage grid-light highlight shine relief material-over
// ge:keywords entity-material modern-look
// ge:skill brush render
// ge:test tests/brush_material_surface_test.cpp
#pragma once

#include <cstdint>

#include "brush/app/material_scene.hpp"
#include "render/material_maps.hpp"

namespace ge::brush::app {

// How a record says so to the shader: past Combine's numbers.
inline constexpr uint32_t kCombineSurface = 3;

// Material `row` of `scene` (one of `add_entity_material`'s, its first stage showing `colour`)
// given what it is made of: the packed picture joins the scene's, and the occlusion goes in the
// colour's alpha, which an opaque stage does not read. Called before the scene's draw is created.
// False, and nothing done, for a material whose first stage shows no one picture of its own or
// blends, or when the pictures do not pack (`pack_material_maps`). A material that has one keeps it
// (true).
bool wear_surface(MaterialScene& scene, uint32_t row, const render::MaterialPictures& pictures);

// Material `row` given what glows on it: `glow`'s colours added over its stages, whatever lights
// it, laid as its first stage's picture is. Called before the scene's draw is created. False, and
// nothing done, for a material `wear_surface` would refuse.
bool wear_glow(MaterialScene& scene, uint32_t row, const assets::Image& glow);

// Whether any material of `scene` has one: a draw over a frame then builds the shader that reads
// it.
bool wears_surfaces(const MaterialScene& scene);

}  // namespace ge::brush::app
