// A GAME'S OWN THINGS LIT BY THE LIVING LIGHT (r_living): which of a frame's meshes make one figure
// of the light (a player with the gun in his hand, an item, a shot, the piece of a body), the box
// it stands in and the number it keeps from frame to frame, for each to be lit by the lamps that
// reach it as our own models are (brush/app/material_living.hpp). Only a mesh whose material asks
// for the light grid's light is lit here: a glow, a shell or a mark over a head is none.
//
// ge:summary A game's own figures, items, pieces and held gun as figures of the living light
// ge:keywords r_living living-light things lit_things held-gun item figure grouping
// ge:skill render shooter
// ge:test tests/shooters_edge_things_living_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "shooters_edge/client/world_things.hpp"

namespace ge::brush {
struct LightGrid;
namespace app {
struct MaterialLook;
struct MaterialScene;
}  // namespace app
}  // namespace ge::brush

namespace shooters_edge::client {

// The numbers of a game's own things among the living light's figures, past every entity our own
// models carry: a thing of entity n is kThingKeys + n, one that is nobody's under −kThingKeys, the
// loose ones under twice that, and the gun before the viewer's eyes the last.
inline constexpr int kThingKeys = 1 << 20;
inline constexpr int kHeldKey = -3 * kThingKeys;

// The number of `casters[which]`: its entity's, or, for one that is nobody's and for a second thing
// of one entity (the body he left, once he stands again), one by its place in the list.
int thing_key(std::span<const ThingsCaster> casters, size_t which);

struct LitThing {
  uint32_t first = 0, count = 0;  // the frame's meshes it is made of
  int key = 0;
  bool casts = false;  // one of the casters: its shadow is thrown where its triangles were read
  bool held = false;   // the gun before the viewer's eyes
  float lo[3] = {}, hi[3] = {};  // its box, engine metres
  float own[6][3] = {};          // own_light's
  float least_light = 1;         // the most of its meshes' (brush/app/material_draw.hpp)
};

// Those of a frame's things into `out`: the held gun, the casters in their order, then what casts
// nothing, each run of meshes that stand about one place. None whose meshes ask for no light, nor
// one that keeps the light its game gave it (PlacedMesh::keeps_light) and throws no shadow.
void lit_things(const ThingsDrawn& drawn, const ge::brush::app::MaterialScene& scene,
                std::vector<LitThing>& out);

// THE LIGHT THE GAME'S OWN RULE GIVES `t` WHERE IT STANDS (brush/app/grid_light.hpp), the moment's
// lights left out: what white paint shows on a side turned to +x -x +y -y +z -z (the engine's
// axes), in the frame's whites. It is the least the lamps leave it (least_living_light): a player
// in a dim hall, or seen against the lamps, is seen as well as with r_quality 0.
void own_light(const ge::brush::LightGrid& grid, const ge::brush::app::MaterialLook& look,
               LitThing& t);

}  // namespace shooters_edge::client
