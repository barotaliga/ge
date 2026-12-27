// A BRUSH MAP AS A LIGHT WORLD: its faces as the triangles, materials and lamps the engine's light
// solvers read (bake/scene.hpp), in engine metres. Two things are lit from it: the rebaked
// lightmaps (rebake.hpp) and the living light (living.hpp), so both see the same lava glow, the
// same lamp panels and the same lamps raised out of the same pools.
//
// - Water lets light through and is left out; lava, slime and a teleporter's field stay as faces
//   that glow up out of their surface, dark from beneath.
// - A lamp's panel (`Texture::lamp`) glows by its strength; a sky face is the open sky.
// - A light a map's maker sank in a glowing pool is raised to just over it and widened.
//
// ge:summary A brush map's faces, glows and lamps as the light solvers' scene
// ge:keywords bsp brush map_scene bake scene rebake living-light glow lava lamp-panel pool lights
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "bake/scene.hpp"
#include "brush/map.hpp"

namespace ge::brush {

// A texture's holes, and how a face's texture coordinates (Vertex::st) read them.
struct TextureHoles {
  bake::Holes picture;
  float per_st[2] = {1, 1};  // how much of the picture one step of `st` crosses
};

// What lights a map, beside its faces.
struct LightInput {
  // Each texture's mean colour, linear 0..1, one a Map::textures entry (missing: mid grey).
  std::vector<std::array<float, 3>> albedo;
  std::vector<bake::Light> lights;  // engine metres, the lightmap's units (bake/scene.hpp)
  float sky[3] = {0, 0, 0};         // the open sky's brightness through a sky face
  // The textures that are partly not there (a fence, a grate, a branch), one a Map::textures
  // entry; an empty one, or past the end: whole. Light goes through a face where its is a hole.
  std::vector<TextureHoles> holes;
};

struct MapSceneOptions {
  bool world_only = false;  // the brush models past the first (doors, lifts) left out: they move
  // With `world_only`: the flat faces of those that rest where the map says (`models_at_rest`) are
  // in it there as open triangles (bake::Scene::tri_open), which take light and stop none.
  bool resting = false;
  bool pass_clear = false;  // the faces that let light through (`Texture::clear`) left out
  // A lamp's panels glow not: their light is among the lights already. And a 38 map's sky faces
  // that give no light are a dark wall, not the sky.
  bool dark_panels = false;
  // The lamps' own models (`lamp_model_47`) left out: a shade a hand from its lamp takes and stops
  // what no tile can hold, and its map lit it by its corners.
  bool pass_lamps = false;
};

// Where a brush model stands while nothing has moved it: off where the file draws it by `off` (m).
struct ModelRest {
  bool known = false;  // else it has no place of its own to be lit at (a trigger, a train)
  float off[3] = {0, 0, 0};
};

// Each of the map's brush models' (the first, the world's: not known), from the entities.
std::vector<ModelRest> models_at_rest(const Map& map);
// The brush model surface `surface` is of.
size_t model_of(const Map& map, uint32_t surface);

struct MapScene {
  // `positions` is one a Map::vertices entry, `lights` LightInput's in their order; no charts.
  bake::Scene scene;
  std::vector<uint32_t> first;    // each surface's first index in `scene.indices`
  std::vector<uint32_t> surface;  // each triangle's Map::surfaces entry
  // A byte a surface: 1 a flat face in the scene that takes light (no sky, no liquid, no curve).
  std::vector<uint8_t> flat;
  std::vector<ModelRest> rest;  // one a brush model with `resting`, else none
};

MapScene map_scene(const Map& map, const LightInput& input, const MapSceneOptions& options = {});

}  // namespace ge::brush
