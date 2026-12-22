// THE LIGHT ON WHAT MOVES THROUGH A 46 MAP, THE CLASSIC PICTURE: a model that is not part of the
// map (a figure, an item, a missile) is lit by the light the map's compiler measured in the open
// air (brush/map.hpp's `LightGrid`), the way the game's own renderer lit it, on the CPU, so
// tests hold every number and a picture matches to the pixel.
//
//   const EntityLight light = entity_light(map.light_grid, scene.look, origin, axes);
//   lit_colour(light, direction, vertex.rgba);          // a vertex's colour for a stage
//
// - **At a place** (`grid_light`): the eight grid points round it are blended by how near each
//   is; a point with no light from all round lies in a wall and is left out, and when those
//   left in weigh under 0.99 in all the sum is scaled up to make up for them. A place outside
//   the box reads its nearest layer of points, weighed as if it lay inside. The stored light is
//   shifted up as the map's lightmaps are (`MaterialLook::light_bits`); the light from all round
//   then counts 0.6 times. The way the one-sided light comes from is the points' own ways
//   blended by the same weights and brought to unit length.
// - **On an entity** (`entity_light`): the place's light with a fixed 32 levels (at the look's
//   light scale) added all round (`least_light` times: a game may leave them out or raise them on
//   some of its things only), the light from all round then capped at white at the light scale; the
//   way the light comes from is turned into the entity's own axes. A map with no grid lights
//   everything alike: 150 levels at the light scale both ways, from a fixed place in the sky. The
//   frame's lights that move (material_light.hpp's `MovingLight`) are then added to the one-sided
//   light alone: each 16 levels of its colour at its own radius, more by the square of how near it
//   stands (never counted nearer than 16 units), and the way the light comes from leans toward each
//   as hard. A light where the entity stands leans it nowhere.
// - **At a vertex** (`lit_colour`): the light from all round, plus the one-sided light times how
//   squarely the vertex faces it (nothing when it faces away), a channel cut to a whole byte and
//   capped at 255.
//
// ge:summary A 46 map's light grid read at a place and an entity's vertex colours from it
// ge:keywords light-grid grid_light entity_light lit_colour lightingdiffuse diffuse-light ambient
// ge:keywords directed light-direction model-light classic-picture quality-0 q3 moving-light
// ge:keywords dynamic-light dlight
// ge:skill brush render
// ge:test tests/brush_grid_light_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "brush/app/material_light.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"

namespace ge::brush::app {

// The light at a place: from all round, from one side, and the way the one-sided light comes
// from (unit length in the map's axes; none where no point lights the place).
struct GridLight {
  float ambient[3] = {};
  float directed[3] = {};
  float toward[3] = {};
};

// The light `grid` stores at `at`. False (and no light) when the map stores none.
bool grid_light(const LightGrid& grid, const MaterialLook& look, const float at[3], GridLight* out);

// An entity's light on a frame: `toward` is in the entity's own axes.
struct EntityLight {
  float ambient[3] = {};
  float directed[3] = {};
  float toward[3] = {};
  uint8_t ambient_bytes[3] = {};
};

// The light on an entity lit at `at` whose axes (forward, left, up) are `axis`, under the
// frame's `lights` that move (one that darkens gives an entity nothing); `least_light`: how many
// times the 32 levels are added all round.
EntityLight entity_light(const LightGrid& grid, const MaterialLook& look, const float at[3],
                         const float axis[3][3], std::span<const MovingLight> lights = {},
                         float least_light = 1);

// The colour of a vertex of that entity whose direction (in the entity's axes) is `direction`.
void lit_colour(const EntityLight& light, const float direction[3], uint8_t rgba[4]);

}  // namespace ge::brush::app
